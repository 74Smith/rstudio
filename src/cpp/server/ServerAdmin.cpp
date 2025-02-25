/*
 * ServerAdmin.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "ServerAdmin.hpp"

#include <shared_core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/CSRFToken.hpp>
#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/LogOptions.hpp>
#include <core/text/TemplateFilter.hpp>
#include <core/SocketRpc.hpp>

#include <monitor/MonitorClient.hpp>

#include <server/ServerObject.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerPaths.hpp>
#include <server/auth/ServerValidateUser.hpp>
#include <server/auth/ServerSecureUriHandler.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerAuthHandlerOverlay.hpp>

#include <server_core/ServerLicense.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include "monitor/MonitorConstants.hpp"
#include "admin/include/admin/AdminConstants.hpp"
#include "ServerActivation.hpp"
#include "ServerJobLauncher.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace admin {

namespace {

std::string adminSuGroupOption()
{
   return server::options().getOverlayOption(kAdminSuperuserGroup);
}

void validateAdminSuperuserLicense()
{
   if (!adminSuGroupOption().empty() &&
       !server_core::license::isProfessionalEdition())
   {
      LOG_WARNING_MESSAGE(
        "The " + std::string(kAdminSuperuserGroup) + " option has been"
        " specified however this version of RStudio Server does not support"
        " admin superuser functions.");
   }
}

bool isAdminRegular(const std::string& username)
{
   std::string adminGroup = server::options().getOverlayOption(kAdminGroup);
   // Need to set an explicit admin group to allow regular admins (or else everyone is an admin)
   if (adminGroup.empty())
      return false;
   return auth::validateUser(username, adminGroup, server::options().authMinimumUserId(), true);
}

bool isAdminSuperuser(const std::string& username)
{
   if (server_core::license::isProfessionalEdition())
   {
      std::string adminSuGroup = adminSuGroupOption();
      if (!adminSuGroup.empty() && auth::validateUser(username,
                                                      adminSuGroup,
                                                      server::options().authMinimumUserId(),
                                                      false))
      {
         return true;
      }

      return server::auth::handler::overlay::isUserAdmin(username);
   }
   else
   {
      return false;
   }
}

bool canSetSignInCookies()
{
   return auth::handler::canSetSignInCookies() &&
          server_core::license::isProfessionalEdition();
}

void showErrorPage(const std::string& userIdentifier,
                   const std::string& errorDescription,
                   const std::string& errorMessage,
                   int statusCode,
                   const core::http::Request& request,
                   core::http::Response& response)
{
   std::ostringstream os;
   std::map<std::string, std::string> vars;
   vars["username"] = request.headerValue(userIdentifier);
   vars["error_message"] = errorMessage;
   vars["error_description"] = errorDescription;
   vars["request_uri"] = string_utils::jsLiteralEscape(request.uri());
   vars["base_uri"] = string_utils::jsLiteralEscape(request.baseUri(core::http::BaseUriUse::External));

   FilePath errorTemplate = FilePath(server::options().wwwLocalPath()).completeChildPath("error.htm");
   core::Error err = core::text::renderTemplate(errorTemplate, vars, os);
   if (err)
   {
      // if we cannot display the error page
      // simply display the textual representation of the error
      // note: this should never happen in a proper deployment
      response.setError(http::status::InternalServerError, errorMessage);
      return;
   }

   std::string body = os.str();

   response.setStatusCode(statusCode);
   response.setContentType("text/html");
   response.setBodyUnencoded(body);
}

bool shouldRefreshCredentials(const http::Response& request)
{
   // we will only not refresh credentials if explicitly told not to
   return (request.headerValue(kRStudioRpcRefreshAuthCreds) != "0");
}

void writeResponse(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                   const http::Response& response)
{
   // check to see if this request should automatically refresh auth credentials
   // if so, copy the auth headers onto the received response
   bool copyHeaders = shouldRefreshCredentials(response);
   http::Headers extraHeaders = copyHeaders ? ptrConnection->response().headers() :
                                              http::Headers();

   ptrConnection->writeResponse(response, true, extraHeaders);
}

void proxyAdminRequest(
         const std::string& userIdentifier,
         boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   const auto adminUserResult = validateAdminRequest(userIdentifier);
   if (!adminUserResult)
   {
      showErrorPage(userIdentifier,
                    "Unauthorized",
                    "You are not authorized to view the page",
                    http::status::Unauthorized,
                    ptrConnection->request(),
                    ptrConnection->response());
      ptrConnection->writeResponse();
      return;
   }
   const auto adminUser = adminUserResult.get();

   // create async client
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ptrConnection->ioContext(), adminSocketPath()));

   // assign request and set extra header with username & su status
   pClient->request().assign(ptrConnection->request());
   setAdminUserProxyHeaders(adminUser, pClient);

   // execute
   pClient->execute(
        boost::bind(writeResponse,ptrConnection, _1),
        boost::bind(&http::AsyncConnection::writeError, ptrConnection, _1));
}

std::string upstreamVersion()
{
   // value to return if we fail
   const char * const kUnknownVersion = "(Unknown)";

   // read the version then trim it
   std::string version;
   FilePath upstreamVersionPath = getServerPathOption(
                                          kServerUpstreamVersionPathOption);
   Error error = core::readStringFromFile(upstreamVersionPath, &version);
   if (error)
   {
      LOG_ERROR(error);
      return kUnknownVersion;
   }
   boost::algorithm::trim(version);

   // if it's empty then log an error and swap in unknown value
   if (version.empty())
   {
      LOG_WARNING_MESSAGE("Unable to read upstream version from " +
                          upstreamVersionPath.getAbsolutePath());
      version = kUnknownVersion;
   }

   // return the version
   return version;
}

void handleLoginAsUser(const std::string& username,
                       const core::http::Request& request,
                       core::http::Response* pResponse)
{
   // this requires superuser membership
   if (!isAdminSuperuser(username))
   {
      pResponse->setError(http::status::Unauthorized, "Unauthorized");
      return;
   }

   // it also requires an auth handler than can have cookies set externally
   if (!canSetSignInCookies())
   {
      pResponse->setError(http::status::NotImplemented, "Not implemented");
      return;
   }

   // check for username and pid url params
   std::string loginAsUsername = request.queryParamValue("username");
   if (loginAsUsername.empty())
   {
      pResponse->setError(http::status::BadRequest,
                          "username parameter missing");
      return;
   }

   // get the pid (it can be empty)
   std::string pid = request.queryParamValue("pid");

   // this is an implicit logout of the current user
   using namespace monitor;
   client().logEvent(Event(kAuthScope,
                           kAuthLogoutEvent,
                           "",
                           username));

   // set the sign in cookies
   server::auth::handler::setSignInCookies(request,
                                           loginAsUsername,
                                           false,
                                           pResponse);

   // log it
   client().logEvent(Event(kAuthScope,
                           kAuthLoginEvent,
                           username, // note impersonating user
                           loginAsUsername));

   std::string path;
   if (!job_launcher::launcherSessionsEnabled(false /*checkLicense*/))
   {
      // determine the path for this pid
      if (!pid.empty())
      {
         // determine the context for this pid
         r_util::SessionContext context = server_core::sessions::sessionContextForPid(loginAsUsername,
                                                                                      pid);

         // determine the url path for the context's scope
         path = r_util::urlPathForSessionScope(context.scope);
      }
      else
      {
         path = "/";
      }
   }
   else
   {
      // build the path based on the session
      std::string sessionId = request.queryParamValue("sessionId");
      if (!sessionId.empty() && sessionId != "null")
      {
         path = "/s/" + sessionId + "/";
      }
      else
      {
         path = "/";
      }
   }

   // redirect to the application
   pResponse->setMovedTemporarily(request, path);
}

std::string getServerStatusString(const core::http::ServerInfo& serverInfo)
{
   double elapsedSec = (double) (serverInfo.elapsedTime.total_milliseconds() / 1000.0);
   if (elapsedSec < 0.0001)
      return "Stats interval just started - no stats available";

   long totalMillis = serverInfo.totalTime.total_milliseconds();
   // A requests/second metric but only considering the wall-clock time it took to deliver the load
   double responseRate = totalMillis != 0 ?
                     serverInfo.numRequests / (totalMillis / 1000.0) :
                     0.0;
   double requestsPerSec = (serverInfo.numRequests + serverInfo.numStreaming) / elapsedSec;

   return "<table class='admin-stats-table'><tr><td>Interval time</td><td>" + core::string_utils::formatDouble(elapsedSec, 3) +
          "s</td><td>Num requests</td><td>" + std::to_string(serverInfo.numRequests) +
          "</td></tr><tr><td>Requests/sec</td><td>" + core::string_utils::formatDouble(requestsPerSec, 3) +
          "</td><td>Rate/sec</td><td>" + core::string_utils::formatDouble(responseRate, 3) +
          "</td></tr><tr><td>Min time</td><td>" + std::to_string(serverInfo.minTime.total_milliseconds()) +
          "ms</td><td>Max time</td><td>" + std::to_string(serverInfo.maxTime.total_milliseconds()) +
          "ms</td></tr><tr><td>Max url</td><td class='admin-stats-url-cell'>" + string_utils::htmlEscape(serverInfo.maxUrl) + "</td><td>Num streaming</td><td>" +
          std::to_string(serverInfo.numStreaming) + "</td></tr></table>";
}

std::string getConnectionInfo(const std::vector<core::http::ConnectionInfo>& connInfoList)
{
   std::string result = "<table class='admin-stats-table'><tr><th>Active URI</th><th>User</th><th>Time</th><th>Sequence</th><th>State</th></tr>\n";
   boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
   for (const core::http::ConnectionInfo& connInfo : connInfoList)
   {
      std::string state;
      if (connInfo.closed)
         state = "closed"; // should never happen
      else if (connInfo.sendingResponse)
         state = "responding";
      else if (connInfo.requestParsed)
         state = "processing";
      else
         state = "reading"; // really this is 'accepted' now but likely to spend more time in reading stage
      boost::posix_time::time_duration requestTime = now - connInfo.startTime;
      result += "<tr><td class='admin-stats-url-cell'>" + string_utils::htmlEscape(connInfo.requestUri) + "</td><td>" +
                connInfo.username + "</td><td>" +
                std::to_string(requestTime.total_seconds()) + "." +
                std::to_string(requestTime.total_milliseconds() % 1000) + "s" + "</td><td>" +
                std::to_string(connInfo.requestSequence) + "</td><td>" +
                state + "</td></tr>\n";
   }
   result += "</table>\n";
   return result;
}

void handleServer(const std::string& username,
                  const core::http::Request& request,
                  core::http::Response* pResponse)
{
   // this requires regular admin privs
   if (!isAdminRegular(username) && !isAdminSuperuser(username))
   {
      pResponse->setError(http::status::Unauthorized, "Unauthorized");
      return;
   }

   std::string logFormStatus;

   if (request.method() != "GET")
   {
      // a csrf token should always be present on the sign in form
      if (!core::http::validateCSRFForm(request, pResponse))
      {
         LOG_ERROR_MESSAGE("Failed to validate update log-levels with invalid CSRF form");
         return;
      }
      http::Fields fields;
      http::util::parseForm(request.body(), &fields);

      std::string fileLevelStr = http::util::urlDecode(
            http::util::fieldValue<std::string>(fields, "fileLogLevel", ""));
      std::string stderrLevelStr = http::util::urlDecode(
            http::util::fieldValue<std::string>(fields, "stderrLogLevel", ""));
      if (!fileLevelStr.empty() && !stderrLevelStr.empty())
      {
         LOG_INFO_MESSAGE("Admin updating log levels: " + fileLevelStr + " " + stderrLevelStr);
         log::LogLevel oldFileLevel = log::getFileLogLevel();
         log::LogLevel oldStderrLevel = log::getStderrLogLevel();
         log::LogLevel newFileLevel = log::logLevelFromStr(string_utils::toUpper(fileLevelStr));
         log::LogLevel newStderrLevel = log::logLevelFromStr(string_utils::toUpper(stderrLevelStr));
         logFormStatus = "";
         if (newFileLevel != oldFileLevel)
         {
            std::string oldFileStr = log::logLevelName(oldFileLevel);
            log::setFileLogLevel(newFileLevel);
            logFormStatus = "Changed file log level from: " + oldFileStr + " to: " + log::logLevelName(newFileLevel);
         }
         if (newStderrLevel != oldStderrLevel)
         {
            std::string oldStderrStr = log::logLevelName(oldStderrLevel);
            log::setStderrLogLevel(newStderrLevel);
            if (!logFormStatus.empty()) logFormStatus += "\n<br/>\n";
            logFormStatus += "Changed stderr log level from: " + oldStderrStr + " to: " + log::logLevelName(newStderrLevel);
         }
         if (logFormStatus.empty())
            logFormStatus = "No changes to log levels";
      }
   }

   std::vector<core::http::ConnectionInfo> connInfoList;
   core::http::ServerInfo serverInfo;

   long sequenceNumber = server::server()->getServerInfoSnapshot(connInfoList, serverInfo, false);
   std::string serverStatus = getServerStatusString(serverInfo);
   std::string connectionInfo = getConnectionInfo(connInfoList);

   // process the main page template and return it
   std::string csrfToken = request.cookieValue(kCSRFTokenCookie);
   std::map<std::string,std::string> vars;
   vars["username"] = request.headerValue(kAdminUsernameHeader);
   vars["host"] = request.host();
   vars["server_form_status"] = logFormStatus;

   vars["file_log_error_sel"] = "";
   vars["file_log_warn_sel"] = "";
   vars["file_log_info_sel"] = "";
   vars["file_log_debug_sel"] = "";
   vars["file_log_off_sel"] = "";
   vars["stderr_log_error_sel"] = "";
   vars["stderr_log_warn_sel"] = "";
   vars["stderr_log_info_sel"] = "";
   vars["stderr_log_debug_sel"] = "";
   vars["stderr_log_off_sel"] = "";

   log::LogLevel fileLogLevel = log::getFileLogLevel();
   log::LogLevel stderrLogLevel = log::getStderrLogLevel();
   std::string fileSelVar = "file_log_" + string_utils::toLower(log::logLevelName(fileLogLevel)) + "_sel";
   std::string stderrSelVar = "stderr_log_" + string_utils::toLower(log::logLevelName(stderrLogLevel)) + "_sel";
   vars[fileSelVar] = vars[stderrSelVar] = "selected";
   vars["request_info"] = serverStatus;
   vars["total_requests"] = std::to_string(sequenceNumber);
   vars["current_request_table"] = connectionInfo;
   vars["csrf_token"] = string_utils::htmlEscape(csrfToken, true /* isAttribute */);
   vars["csrf_token_meta"] = kCSRFTokenCookie;
   std::ostringstream pageStream;
   FilePath adminPath = getServerPathOption(kAdminWwwPath);
   FilePath indexTemplate = adminPath.completeChildPath("templates/server.html");
   rstudio::core::text::renderTemplate(indexTemplate, vars, pageStream);

   // prevent framing this page
   pResponse->setFrameOptionHeaders(options().wwwFrameOrigin());

   // disable caching since CSRF token changes every session
   pResponse->setNoCacheHeaders();

   pResponse->setContentType("text/html");
   pResponse->setCacheableBody(pageStream.str(), request);
}

void handleAdminDisabled(const std::string& username,
                         const core::http::Request& request,
                         core::http::Response* pResponse)
{
   pResponse->setMovedTemporarily(request, "/enabling-admin-tools.htm");
}

} // anonymous namespace

boost::optional<AdminUser> validateAdminRequest(
    const std::string& userIdentifier)
{
   // map to local username
   std::string username = auth::handler::userIdentifierToLocalUsername(
      userIdentifier);

   // validate that user belongs to an admin group
   const auto isSuperuser = isAdminSuperuser(username);
   if (isAdminRegular(username) || isSuperuser)
   {
      return AdminUser{username, isSuperuser};
   };
   return boost::none;
}

void setAdminUserProxyHeaders(
   const AdminUser& adminUser,
   boost::shared_ptr<core::http::IAsyncClient> ptrClient)
{
   // assign request and set extra header with username & su status
   ptrClient->request().setHeader(kAdminUsernameHeader, adminUser.username);
   ptrClient->request().setHeader(kAdminSuperuserHeader, adminUser.isSuperuser ? "1" : "0");
   ptrClient->request().setHeader(
       kAdminLoginAsUserHeader,
       (adminUser.isSuperuser && auth::handler::canSetSignInCookies()) ? "1" : "0");
}

Error initialize()
{
   // admin functionality disabled when server is in offline mode
   if (server::options().serverOffline())
      return Success();

   if (getServerBoolOption(kAdminEnabled))
   {
      // validate license requirements (just prints a warning)
      validateAdminSuperuserLicense();

      // add uri handlers
      uri_handlers::addBlocking("/admin/server",
                                auth::secureHttpHandler(handleServer,
                                                        true, false));

      uri_handlers::add("/admin",
                        auth::secureAsyncHttpHandler(proxyAdminRequest, true, true, false));

      uri_handlers::addBlocking("/auth-login-as-user",
                                auth::secureHttpHandler(handleLoginAsUser,
                                                        true, false));

      // args
      std::vector<std::string> args;
      args.push_back("--" kAdminMonitorDataPath);
      args.push_back(getServerPathOption(kMonitorDataPath).getAbsolutePath());
      args.push_back("--" kAdminMonitorMinuteArchiveDays);
      const int kMinutesPerDay = 1440;
      int archiveDays = kMonitorRrdArchiveOneMinute / kMinutesPerDay;
      args.push_back(safe_convert::numberToString(archiveDays));
      args.push_back("--" kAdminRrdRrdToolBinary);
      args.push_back(getServerPathOption(kMonitorRrdRrdtoolBinary)
                                                            .getAbsolutePath());
      args.push_back("--" kAdminWwwPath);
      args.push_back(getServerPathOption(kAdminWwwPath).getAbsolutePath());
      args.push_back("--" kAdminUpstreamVersion);
      args.push_back(upstreamVersion());
      args.push_back("--" kAdminWwwFrameOrigin);
      args.push_back(options().wwwFrameOrigin());
      args.push_back("--" kAdminMonitorLogUseServerTimeZone);
      args.push_back(options().getOverlayOption(kAdminMonitorLogUseServerTimeZone));
      args.push_back("--" kLauncherSessionsEnabled);
      args.push_back(job_launcher::launcherSessionsEnabled(false /*checkLicense*/) ? "1" : "0");

      // environment
      core::system::Options environment;
      environment.push_back(std::make_pair(
                                 kMonitorSharedSecretEnvVar,
                                 server::options().monitorSharedSecret()));
      environment.push_back(std::make_pair(
                                 kServerRpcSecretEnvVar,
                                 core::socket_rpc::secret()));
      environment.push_back(std::make_pair(
                                 kServerAdminSocketPathEnvVar,
                                 adminSocketPath().getAbsolutePath()));
      environment.push_back(std::make_pair(
                                 kServerTmpDirEnvVar,
                                 serverTmpDir().getAbsolutePath()));
      environment.push_back(std::make_pair(
                                 kServerLocalSocketPathEnvVar,
                                 serverLocalSocketPath().getAbsolutePath()));
      environment.push_back(std::make_pair(
                                 kMonitorSocketPathEnvVar,
                                 monitorSocketPath().getAbsolutePath()));
      environment.push_back(std::make_pair(
                                 kServerRpcSocketPathEnvVar,
                                 serverRpcSocketPath().getAbsolutePath()));
      environment.push_back(std::make_pair(
                                 kSessionTmpDirEnvVar,
                                 sessionTmpDir().getAbsolutePath()));

      core::system::xdg::forwardXdgEnvVars(&environment);
      log::forwardLogOptionsEnvVars(&environment);

      // register
      FilePath adminPath = getServerPathOption(kAdminPath);
      processMonitor().registerProcess(adminPath,
                                       args,
                                       environment,
                                       false);
   }
   else
   {
      uri_handlers::addBlocking(
                       "/admin",
                        auth::secureHttpHandler(handleAdminDisabled, true));

   }
   
   return Success();
}

} // namespace admin
} // namespace server
} // namespace rstudio

