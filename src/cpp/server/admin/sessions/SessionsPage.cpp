/*
 * SessionsPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/sessions/SessionsPage.hpp>

#include <iostream>

#include <boost/make_shared.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/algorithm/string/split.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/text/TemplateFilter.hpp>

#include <core/system/System.hpp>

#include <shared_core/json/Json.hpp>

#include <core/http/LocalStreamAsyncClient.hpp>

#include <core/r_util/RSessionContext.hpp>

#include <core/system/Environment.hpp>

#include <server_core/sessions/ActiveSessions.hpp>
#include <server_core/sessions/SessionLocalStreams.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include <monitor/MonitorClient.hpp>

#include <admin/AdminConstants.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>
#include <admin/AdminDataTable.hpp>

#include <admin/sessions/Sessions.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace sessions {

namespace {

class SessionsDataTable : public DataTable<SessionInfo>
{
public:
   SessionsDataTable(bool isSuperuser, bool canLoginAsUser, bool launcherSessions)
      : DataTable<SessionInfo>(
           "sessions",
           "Active Sessions",
           50,
           true, // show border
           true, // condensed
           columns(isSuperuser, launcherSessions),
           SortSpec(1, false)),
        isSuperuser_(isSuperuser),
        canLoginAsUser_(canLoginAsUser),
        launcherSessions_(launcherSessions)
   {
   }

private:
   bool includeRow(const SessionInfo& row, const std::string& term) const
   {
      return boost::algorithm::icontains(row.username, term);
   }

   json::Object rowAsJson(const SessionInfo& row) const
   {
      using namespace safe_convert;
      using namespace boost::posix_time;
      using namespace admin::utils;
      json::Object entryJson;
      entryJson["0"] = row.sessionId;

      if (launcherSessions_)
         entryJson["1"] = row.workbench;

      // do
      if (row.pid <= 0 && launcherSessions_)
         entryJson[launcherSessions_ ? "2" : "1"] = "N/A";
      else
         entryJson[launcherSessions_ ? "2" : "1"] = formatNumber(row.pid);

      entryJson[launcherSessions_ ? "3" : "2"] = formatUserLink(row.username);
      time_duration duration = microsec_clock::universal_time() - row.startTime;
      entryJson[launcherSessions_ ? "4" : "3"] = formatSeconds(duration.total_seconds());
      entryJson[launcherSessions_ ? "5" : "4"] = launcherSessions_ ? "Loading..." : formatSeconds(row.cpu);
      entryJson[launcherSessions_ ? "6" : "5"] = launcherSessions_ ? "Loading..." : formatPercent(row.cpuPercent);
      entryJson[launcherSessions_ ? "7" : "6"] = launcherSessions_ ? "Loading..." : formatMB(row.memory);

      // only draw the memory percent row when not using launcher sessions
      // memory percent doesn't really make sense in that paradigm, and even
      // if it does it cannot be properly captured by the Job Launcher
      if (!launcherSessions_)
         entryJson["7"] = formatPercent(row.memoryPercent);

      if (isSuperuser_)
      {
         entryJson["8"] = actionsHTML(row.username, row.pid, row.sessionId, row.workbench);
      }

      // row highlight for high cpu usage
      if (row.cpuPercent > 50)
         entryJson["DT_RowClass"] = "warning";

      return entryJson;
   }

   static std::vector<Column> columns(bool isSuperuser, bool launcherSessions)
   {
      std::vector<Column> cols;
      cols.push_back(Column("Session ID", "", compareSessionId, false));
      if (launcherSessions)
         cols.push_back(Column("Workbench", "", compareWorkbench, false));
      cols.push_back(Column("Pid", "", comparePid, false));
      cols.push_back(Column("Username", "", compareUsername, false));
      cols.push_back(Column("Duration", kColAlignCenter, compareDuration));
      cols.push_back(Column("CPU Time", kColAlignCenter, compareCpuTime));
      cols.push_back(Column("CPU %", kColAlignCenter, compareCpuPercent));
      cols.push_back(Column("Mem", kColAlignCenter, compareMem));
      if (!launcherSessions)
         cols.push_back(Column("Mem %", kColAlignCenter, compareMemPercent));
      if (isSuperuser)
         cols.push_back(Column("Actions", kColAlignCenter));
      return cols;
   }

   static bool compareSessionId(const SessionInfo& a, const SessionInfo& b)
   {
      return a.sessionId < b.sessionId;
   }

   static bool compareWorkbench(const SessionInfo& a, const SessionInfo& b)
   {
      return a.workbench < b.workbench;
   }

   static bool comparePid(const SessionInfo& a, const SessionInfo& b)
   {
      return a.pid < b.pid;
   }

   static bool compareUsername(const SessionInfo& a, const SessionInfo& b)
   {
      return a.username < b.username;
   }

   static bool compareDuration(const SessionInfo& a, const SessionInfo& b)
   {
      return a.startTime > b.startTime;
   }

   static bool compareCpuTime(const SessionInfo& a, const SessionInfo& b)
   {
      return a.cpu < b.cpu;
   }

   static bool compareCpuPercent(const SessionInfo& a, const SessionInfo& b)
   {
      return a.cpuPercent < b.cpuPercent;
   }

   static bool compareMem(const SessionInfo& a, const SessionInfo& b)
   {
      return a.memory < b.memory;
   }

   static bool compareMemPercent(const SessionInfo& a, const SessionInfo& b)
   {
      return a.memoryPercent < b.memoryPercent;
   }

   std::string actionsHTML(const std::string& username,
                           PidType pid,
                           const std::string& sessionId,
                           const std::string& workbench) const
   {
      const char * const kButtonSpacer = "&nbsp;";
      std::ostringstream ostr;

      if (workbench == kWorkbenchRStudio)
      {
      ostr << makeButton("icon-download-alt",
                         "Suspend the session",
                         "Suspend",
                         username,
                         pid,
                         sessionId,
                         workbench)
           << kButtonSpacer << kButtonSpacer;
      }

      ostr << makeButton("icon-ban-circle",
                         "Forcibly terminate the session",
                         "Terminate",
                         username,
                         pid,
                         sessionId,
                         workbench);

      if (canLoginAsUser_)
      {
           ostr << kButtonSpacer << kButtonSpacer
                << kButtonSpacer << kButtonSpacer
                << makeButton("icon-signin",
                              "Login as user and assume control of session",
                              "Impersonate",
                              username,
                              pid,
                              sessionId,
                              workbench);
      }

      return ostr.str();
   }

   std::string makeButton(const std::string& icon,
                          const std::string& title,
                          const std::string& action,
                          const std::string& username,
                          PidType pid,
                          const std::string& sessionId,
                          const std::string& workbench) const
   {
      std::string reloadDataTable = "function() "
            "{$('.sessions-data-table').dataTable().fnClearTable(true);}";

      boost::format fmt(
               "<a class='btn btn-mini' title='%1%'"
               "   onclick=\"doSession%2%('%3%', '%4%', '%7%', '%8%', %6%); return false;\">"
               "     <i class='%5% admin-button-icon'></i>"
               "</a>");

      return boost::str(fmt %
                        title %
                        action %
                        string_utils::jsLiteralEscape(username) %
                        pid %
                        icon %
                        reloadDataTable %
                        sessionId %
                        workbench);
   }

private:
   bool isSuperuser_;
   bool canLoginAsUser_;
   bool launcherSessions_;
};

void handleActiveSessions(
      const std::vector<SessionInfo>& sessions,
      bool isSuperuser,
      bool canLoginAsUser,
      boost::shared_ptr<core::http::AsyncConnection> pConnection,
      bool launcherSessions = false)
{
   SessionsDataTable ds(isSuperuser, canLoginAsUser, launcherSessions);
   ds.handleRequest(pConnection->request(),
                    sessions,
                    &pConnection->response());

   pConnection->writeResponse();
}

void onGetActiveLauncherSessions(const std::vector<server_core::sessions::SessionInfo>& sessions,
                                 bool isSuperuser,
                                 bool canLoginAsUser,
                                 boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   std::vector<SessionInfo> sessionInfos;
   activeLauncherSessionInfoToAdminSessionInfo(sessions, &sessionInfos);

   handleActiveSessions(sessionInfos, isSuperuser, canLoginAsUser, pConnection, true);
}

void sessionsDataSourceHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // check for privs
   using namespace admin::utils;
   bool isSuperuser = isRequestFromSuperuser(pConnection->request());
   bool canLogin = canLoginAsUser(pConnection->request());

   Error error;
   if (rstudio::admin::options().launcherSessions())
   {
      error = server_core::sessions::getActiveLauncherSessions(
               pConnection, boost::bind(onGetActiveLauncherSessions, _1, isSuperuser, canLogin, pConnection),
               rstudio::admin::options().rpcSharedSecret());
   }
   else
   {
      std::vector<SessionInfo> sessions;
      error = getActiveSessions(&sessions);
      if (!error)
      {
         handleActiveSessions(sessions, isSuperuser, canLogin, pConnection);
      }
   }

   if (error)
   {
      pConnection->writeError(error);
   }
}

void handleSessionRpcResponse(
      boost::shared_ptr<core::http::AsyncConnection> pConnection,
      const http::Response& response)
{
   pConnection->writeResponse(response);
}

void handleSessionRpcError(
      boost::shared_ptr<core::http::AsyncConnection> pConnection,
      const Error& error)
{
   pConnection->writeError(error);
}


void sendMethodToSession(
      boost::shared_ptr<core::http::AsyncConnection> pConnection,
      const std::string& username,
      const std::string& pidStr,
      const std::string& sessionId,
      const std::string& method,
      const json::Array& params = json::Array())
{
   // ensure privs
   if (!admin::utils::isRequestFromSuperuser(pConnection->request()))
   {
      pConnection->response().setError(http::status::Unauthorized,
                                       "Unauthorized");
      pConnection->writeResponse();
   }

   if (!rstudio::admin::options().launcherSessions())
   {
      pid_t pid = safe_convert::stringTo(pidStr, -1);
      server_core::sessions::sendMethodToSession(pConnection->ioService(), username, method, params, pid,
                                                 boost::bind(handleSessionRpcResponse, pConnection, _1),
                                                 boost::bind(handleSessionRpcError, pConnection, _1));
   }
   else
   {
      server_core::sessions::sendMethodToLauncherSession(
               pConnection->ioService(),
               sessionId,
               username,
               method,
               params,
               rstudio::admin::options().rpcSharedSecret(),
               boost::bind(handleSessionRpcResponse, pConnection, _1),
               boost::bind(handleSessionRpcError, pConnection, _1));
   }
}

void logSessionEvent(int eventId, const http::Request& request)
{
   std::string adminUsername = request.headerValue(kAdminUsernameHeader);
   std::string sessionUsername = request.queryParamValue("username");
   PidType pid = request.queryParamValue<PidType>("pid", 0);

   monitor::Event event(monitor::kSessionScope,
                        eventId,
                        adminUsername,
                        sessionUsername,
                        pid);

   monitor::client().logEvent(event);
}

void suspendSessionHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // log with monitor
   logSessionEvent(kSessionAdminSuspend, pConnection->request());

   json::Array paramsJson;
   paramsJson.push_back(json::Value(true));
   sendMethodToSession(pConnection,
                       pConnection->request().queryParamValue("username"),
                       pConnection->request().queryParamValue("pid"),
                       pConnection->request().queryParamValue("sessionId"),
                       "suspend_session",
                       paramsJson);
}

void terminateSessionHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // log with monitor
   logSessionEvent(kSessionAdminTerminate, pConnection->request());

   std::string workbench = pConnection->request().queryParamValue("workbench");
   if (workbench != kWorkbenchRStudio && admin::options().launcherSessions())
   {
      // Jupyter sessions must be forcefully (sig)killed - there is no abort method
      json::Array params;
      params.push_back(json::Value(pConnection->request().queryParamValue("sessionId")));
      params.push_back(json::Value(pConnection->request().queryParamValue("username")));

      server_core::sessions::sendMethodToLocalServer(
               pConnection->ioService(),
               "job_launcher_rpc/kill_session",
               params,
               options().rpcSharedSecret(),
               boost::bind(handleSessionRpcResponse, pConnection, _1),
               boost::bind(handleSessionRpcError, pConnection, _1));
   }
   else
   {
      // send abort method
      json::Array params;
      params.push_back(json::Value(""));

      sendMethodToSession(pConnection,
                          pConnection->request().queryParamValue("username"),
                          pConnection->request().queryParamValue("pid"),
                          pConnection->request().queryParamValue("sessionId"),
                          "abort",
                          params);
   }
}

void sessionUtilizationHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   auto onError = [=](const Error& error)
   {
      LOG_ERROR(error);
      pConnection->writeError(error);
   };

   auto onResponse = [=](const json::Object& util)
   {
      // do not refresh credentials since this is called automatically when data is refreshed
      pConnection->response().addHeader(kRStudioRpcRefreshAuthCreds, "0");

      pConnection->response().setBody(util.write());
      pConnection->writeResponse();
   };

   Error error = server_core::sessions::getLauncherSessionUtilization(
            pConnection->request().queryParamValue("sessionId"),
            pConnection->request().queryParamValue("username"),
            pConnection, onResponse, admin::options().rpcSharedSecret());

   if (error)
      onError(error);
}

void licenseUsageHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::Value result;
   FilePath socketPath(core::system::getenv(kServerRpcSocketPathEnvVar));
   Error error = core::socket_rpc::invokeRpc(socketPath,
                                             "/user-licensing-limits",
                                             json::Object(),
                                             &result);
   if (!error)
   {
      json::JsonRpcResponse response;
      if (response.parse(result, &response) &&
          response.result().isObject())
      {
         const json::Object& licenseLimits = response.result().getObject();

         int maxUsers = 0, maxSessions = 0, currentUsers = 0, currentSessions = 0;
         error = json::readObject(licenseLimits,
                                  "maxUsers", &maxUsers,
                                  "maxSessions", &maxSessions,
                                  "currentUsers", &currentUsers,
                                  "currentSessions", &currentSessions);
         if (!error)
         {
            json::Object responseObj;
            responseObj["maxUsers"] = maxUsers;
            responseObj["maxSessions"] = maxSessions;
            responseObj["currentUsers"] = currentUsers;
            responseObj["currentSessions"] = currentSessions;

            // do not refresh credentials since graphs are updated automatically
            pConnection->response().addHeader(kRStudioRpcRefreshAuthCreds, "0");

            pConnection->response().setBody(responseObj.write());
            pConnection->writeResponse();
         }
         else
         {
            pConnection->writeError(error);
            LOG_ERROR(error);
         }
      }
      else
      {
         pConnection->writeError(Error(json::errc::ParseError, ERROR_LOCATION));
         LOG_ERROR_MESSAGE("user-licensing-limits RPC returned invalid object: " + result.write());
      }
   }
   else
   {
      pConnection->writeError(error);
      LOG_ERROR(error);
   }
}

Error renderSessions(const core::http::Request& request, std::ostream& ostr)
{
   // sessions datatable (check privs to see what actions are available)
   std::map<std::string,std::string> vars;
   bool isSuperuser = admin::utils::isRequestFromSuperuser(request);
   bool canLogin = admin::utils::canLoginAsUser(request);

   bool launcherSessions = admin::options().launcherSessions();
   vars["datatable"] = SessionsDataTable(isSuperuser,
                                         canLogin,
                                         launcherSessions).tableHTML();
   vars["launcherSessions"] = launcherSessions ? "true" : "false";

   FilePath sessionsTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/sessions.html");
   return core::text::renderTemplate(sessionsTemplate, vars, ostr);
}

} // anonymous namespace

Error initializeSessionsPage()
{
   core::socket_rpc::initializeSecret(admin::options().rpcSharedSecret());

   admin::addHandler("sessions-data-source", sessionsDataSourceHandler);
   admin::addHandler("suspend-session", suspendSessionHandler);
   admin::addHandler("terminate-session", terminateSessionHandler);
   admin::addHandler("session-utilization", sessionUtilizationHandler);
   admin::addHandler("license-usage", licenseUsageHandler);

   admin::addPageHandler("sessions", renderSessions);

   return Success();
}

} // namespace sessions
} // namespace admin
} // namespace rstudio
