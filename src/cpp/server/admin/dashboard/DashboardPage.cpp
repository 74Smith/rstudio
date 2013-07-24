/*
 * DashboardPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/dashboard/DashboardPage.hpp>

#include <iostream>

#include <boost/make_shared.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/algorithm/string/split.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/System.hpp>

#include <core/json/Json.hpp>

#include <core/http/LocalStreamAsyncClient.hpp>

#include <session/SessionLocalStreams.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>
#include <admin/AdminDataTable.hpp>

#include <admin/sessions/Sessions.hpp>

using namespace core;
using namespace admin::sessions;

namespace admin {
namespace dashboard {

namespace {

class SessionsDataTable : public DataTable<SessionInfo>
{
public:
   SessionsDataTable(bool isSuperuser, bool canLoginAsUser)
      : DataTable<SessionInfo>(
           "sessions",
           "Active Sessions",
           50,
           true, // show border
           true, // condensed
           columns(isSuperuser),
           SortSpec(1, false),
           false, // don't include header
           "<'row-fluid'<'span12't>>"
           "<'row-fluid'<'span4'i><'span3'r><'span5'p>>"),
        isSuperuser_(isSuperuser),
        canLoginAsUser_(canLoginAsUser)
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
      entryJson["0"] = formatNumber(row.pid);
      entryJson["1"] = formatUserLink(row.username);
      time_duration duration = microsec_clock::universal_time() - row.startTime;
      entryJson["2"] = formatSeconds(duration.total_seconds());
      entryJson["3"] = formatSeconds(row.cpu);
      entryJson["4"] = formatPercent(row.cpuPercent);
      entryJson["5"] = formatMB(row.memory);
      entryJson["6"] = formatPercent(row.memoryPercent);
      if (isSuperuser_)
         entryJson["7"] = actionsHTML(row.username);

      // row highlight for high cpu usage
      if (row.cpuPercent > 50)
         entryJson["DT_RowClass"] = "warning";

      return entryJson;
   }

   static std::vector<Column> columns(bool isSuperuser)
   {
      std::vector<Column> cols;
      cols.push_back(Column("Pid", "", comparePid, false));
      cols.push_back(Column("Username", "", compareUsername, false));
      cols.push_back(Column("Duration", kColAlignCenter, compareDuration));
      cols.push_back(Column("CPU Time", kColAlignCenter, compareCpuTime));
      cols.push_back(Column("CPU %", kColAlignCenter, compareCpuPercent));
      cols.push_back(Column("Mem", kColAlignCenter, compareMem));
      cols.push_back(Column("Mem %", kColAlignCenter, compareMemPercent));
      if (isSuperuser)
         cols.push_back(Column("Actions", kColAlignCenter));
      return cols;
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

   std::string actionsHTML(const std::string& username) const
   {
      const char * const kButtonSpacer = "&nbsp;";
      std::ostringstream ostr;
      ostr << makeButton("icon-download-alt",
                         "Suspend the session",
                         "Suspend",
                         username)
           << kButtonSpacer << kButtonSpacer
           << makeButton("icon-ban-circle",
                         "Forcibly terminate the session",
                         "Terminate",
                         username);

      if (canLoginAsUser_)
      {
           ostr << kButtonSpacer << kButtonSpacer
                << kButtonSpacer << kButtonSpacer
                << makeButton("icon-signin",
                              "Login as user and assume control of session",
                              "Impersonate",
                              username);
      }

      return ostr.str();
   }

   std::string makeButton(const std::string& icon,
                          const std::string& title,
                          const std::string& action,
                          const std::string& username) const
   {
      std::string reloadDataTable = "function() "
            "{$('.sessions-data-table').dataTable().fnClearTable(true);}";

      boost::format fmt(
               "<a class='btn btn-mini' title='%1%'"
               "   onclick=\"doSession%2%('%3%', %5%); return false;\">"
               "     <i class='%4% admin-button-icon'></i>"
               "</a>");

      return boost::str(fmt %
                        title %
                        action %
                        username %
                        icon %
                        reloadDataTable);
   }

private:
   bool isSuperuser_;
   bool canLoginAsUser_;
};

void onActiveSessionsCompleted(
      const std::vector<SessionInfo>& sessions,
      bool isSuperuser,
      bool canLoginAsUser,
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   SessionsDataTable ds(isSuperuser, canLoginAsUser);
   ds.handleRequest(pConnection->request(),
                    sessions,
                    &pConnection->response());

   pConnection->writeResponse();
}


void sessionsDataSourceHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // check for privs
   using namespace admin::utils;
   bool isSuperuser = isRequestFromSuperuser(pConnection->request());
   bool canLogin = canLoginAsUser(pConnection->request());

   Error error = getActiveSessions(boost::bind(onActiveSessionsCompleted,
                                    _1, isSuperuser, canLogin, pConnection));
   if (error)
      pConnection->writeError(error);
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

   // build rpc call
   json::Object rpcJson;
   rpcJson["method"] = method;
   rpcJson["params"] = params;
   std::ostringstream ostr;
   json::write(rpcJson, ostr);

   // send http request asynchronously to the session
   FilePath streamPath = session::local_streams::streamPath(username);
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(pConnection->ioService(), streamPath));
   http::Request& sessionRequest = pClient->request();
   sessionRequest.setMethod("POST");
   sessionRequest.setUri("/rpc/" + method);
   sessionRequest.setHeader("Accept", "application/json");
   sessionRequest.setHeader("Connection", "close");
   sessionRequest.setContentType("application/json");
   sessionRequest.setBody(ostr.str());
   pClient->execute(boost::bind(handleSessionRpcResponse, pConnection, _1),
                    boost::bind(handleSessionRpcError, pConnection, _1));
}

void suspendSessionHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   json::Array paramsJson;
   paramsJson.push_back(true);
   sendMethodToSession(pConnection,
                       pConnection->request().queryParamValue("username"),
                       "suspend_session",
                       paramsJson);
}

void terminateSessionHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   sendMethodToSession(pConnection,
                       pConnection->request().queryParamValue("username"),
                       "abort");
}

const char * const kUnknown = "(Unknown)";

struct SystemUtilization
{
   SystemUtilization()
      : cpuUsage(kUnknown),
        memoryUsage(kUnknown),
        activeSessions(kUnknown),
        systemLoad(kUnknown),
        swapUsage(kUnknown)
   {
   }
   std::string cpuUsage;
   std::string memoryUsage;
   std::string activeSessions;
   std::string systemLoad;
   std::string swapUsage;
};

SystemUtilization getSystemUtilization()
{
   // struct to return
   SystemUtilization util;

   // path to active sessions script
   FilePath sysUtilizationPath = admin::options().metricsPath().childPath(
                                                       "system-utilization");

   // run it
   core::system::ProcessResult result;
   Error error = core::system::runProgram(
                        sysUtilizationPath.absolutePath(),
                        std::vector<std::string>(),
                        std::string(),
                        core::system::ProcessOptions(),
                        &result);
   if (error)
   {
      LOG_ERROR(error);
   }
   else if (result.exitStatus != EXIT_SUCCESS)
   {
      LOG_ERROR_MESSAGE("Error running system-utilization script: " +
                        result.stdErr);
   }
   else
   {
      // parse the returned output
      std::string info = boost::algorithm::trim_copy(result.stdOut);
      std::vector<std::string> fields;
      boost::algorithm::split(fields,
                              info,
                              boost::algorithm::is_any_of(":"));
      if (fields.size() == 7)
      {
         using namespace core::safe_convert;
         double cpuPercent = stringTo<double>(fields[0], 0);
         double memoryPercent = stringTo<double>(fields[1], 0);
         double totalMemory = stringTo<double>(fields[2], 0);
         std::string activeSessions = fields[3];
         double loadAverage = stringTo<double>(fields[4], 0);
         std::string numCpus = fields[5];
         double swapUsage = stringTo<double>(fields[6], 0);

         util.cpuUsage = utils::formatPercent(cpuPercent) + "%";
         boost::format fmt("%1%%% of %2%");
         util.memoryUsage = boost::str(
              fmt % utils::formatPercent(memoryPercent)
                  % utils::formatMB(totalMemory));
         util.activeSessions = activeSessions;
         boost::format loadFmt("%1.1f of %d CPUs");
         util.systemLoad = boost::str(loadFmt % loadAverage % numCpus);
         util.swapUsage = utils::formatPercent(swapUsage) + "%";
      }
      else
      {
         LOG_WARNING_MESSAGE("Non-matching system-utilization info: " + info);
      }
   }

   return util;
}

Error renderDashboard(const core::http::Request& request, std::ostream& ostr)
{
   // charts dependencies
   std::map<std::string,std::string> vars;
   vars["charts"] = utils::importChartsHTML();

   // system utilization
   SystemUtilization util = getSystemUtilization();
   vars["cpu_usage"] = util.cpuUsage;
   vars["memory_usage"] = util.memoryUsage;
   vars["active_sessions"] = util.activeSessions;
   vars["system_load"] = util.systemLoad;
   vars["swap_usage"] = util.swapUsage;

   // sessions datatable (check privs to see what actions are available)
   bool isSuperuser = admin::utils::isRequestFromSuperuser(request);
   bool canLogin = admin::utils::canLoginAsUser(request);
   vars["sessions_datatable"] = SessionsDataTable(isSuperuser,canLogin)
                                                               .tableHTML();
   return utils::renderTemplate("dashboard.html", vars, ostr);
}

} // anonymous namespace

Error initializeDashboardPage()
{
   admin::addPageHandler("dashboard", renderDashboard);

   admin::addHandler("sessions-data-source", sessionsDataSourceHandler);
   admin::addHandler("suspend-session", suspendSessionHandler);
   admin::addHandler("terminate-session", terminateSessionHandler);

   return Success();
}

} // namespace dashboard
} // namespace admin
