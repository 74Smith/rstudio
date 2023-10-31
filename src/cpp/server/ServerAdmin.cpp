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

#include <shared_core/FilePath.hpp>
#include <core/FileSerializer.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/LogOptions.hpp>
#include <core/text/TemplateFilter.hpp>
#include <core/SocketRpc.hpp>

#include <monitor/MonitorClient.hpp>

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
   // map to local username
   std::string username = auth::handler::userIdentifierToLocalUsername(
                                                             userIdentifier);

   // validate that user belongs to an admin group
   std::string adminGroup = server::options().getOverlayOption(kAdminGroup);
   bool isAdminSu = isAdminSuperuser(username);
   if (!isAdminSu && !auth::validateUser(username, adminGroup, server::options().authMinimumUserId(), true))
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

   // create async client
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ptrConnection->ioService(), adminSocketPath()));

   // assign request and set extra header with username & su status
   pClient->request().assign(ptrConnection->request());
   pClient->request().setHeader(kAdminUsernameHeader, username);
   pClient->request().setHeader(kAdminSuperuserHeader, isAdminSu ? "1" : "0");
   pClient->request().setHeader(
           kAdminLoginAsUserHeader,
           (isAdminSu && auth::handler::canSetSignInCookies()) ? "1" : "0");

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

void handleAdminDisabled(const std::string& username,
                         const core::http::Request& request,
                         core::http::Response* pResponse)
{
   pResponse->setMovedTemporarily(request, "/enabling-admin-tools.htm");
}

} // anonymous namespace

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

