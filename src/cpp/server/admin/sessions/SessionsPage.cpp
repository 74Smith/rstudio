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

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>

#include <core/system/System.hpp>

#include <core/json/Json.hpp>

#include <core/http/LocalStreamAsyncClient.hpp>

#include <core/r_util/RSessionContext.hpp>

#include <session/SessionLocalStreams.hpp>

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
   SessionsDataTable(bool isSuperuser, bool canLoginAsUser)
      : DataTable<SessionInfo>(
           "sessions",
           "Active Sessions",
           50,
           true, // show border
           true, // condensed
           columns(isSuperuser),
           SortSpec(1, false)),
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
         entryJson["7"] = actionsHTML(row.username, row.pid);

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

   std::string actionsHTML(const std::string& username,
                           PidType pid) const
   {
      const char * const kButtonSpacer = "&nbsp;";
      std::ostringstream ostr;
      ostr << makeButton("icon-download-alt",
                         "Suspend the session",
                         "Suspend",
                         username,
                         pid)
           << kButtonSpacer << kButtonSpacer
           << makeButton("icon-ban-circle",
                         "Forcibly terminate the session",
                         "Terminate",
                         username,
                         pid);

      if (canLoginAsUser_)
      {
           ostr << kButtonSpacer << kButtonSpacer
                << kButtonSpacer << kButtonSpacer
                << makeButton("icon-signin",
                              "Login as user and assume control of session",
                              "Impersonate",
                              username,
                              pid);
      }

      return ostr.str();
   }

   std::string makeButton(const std::string& icon,
                          const std::string& title,
                          const std::string& action,
                          const std::string& username,
                          PidType pid) const
   {
      std::string reloadDataTable = "function() "
            "{$('.sessions-data-table').dataTable().fnClearTable(true);}";

      boost::format fmt(
               "<a class='btn btn-mini' title='%1%'"
               "   onclick=\"doSession%2%('%3%', '%4%', %6%); return false;\">"
               "     <i class='%5% admin-button-icon'></i>"
               "</a>");

      return boost::str(fmt %
                        title %
                        action %
                        username %
                        pid %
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

std::string readPid(const core::FilePath& pidFilePath)
{
   std::string pid;
   Error error = core::readStringFromFile(pidFilePath, &pid);
   if (error)
      LOG_ERROR(error);

   return boost::algorithm::trim_copy(pid);
}


bool streamForPidIterator(const FilePath& filePath,
                          const std::string& pid,
                          FilePath* pStreamFile)
{
   if (!filePath.isDirectory() && filePath.extensionLowerCase() == ".pid")
   {
      if (readPid(filePath) == pid)
      {
         *pStreamFile = filePath.parent().childPath(filePath.stem());
         return false; // halt ieration
      }
      else
      {
         return true; // continue iteration
      }
   }
   else
   {
      return true; // continue iteration
   }
}

FilePath streamPathForPid(const std::string& username,
                          const std::string& pid)
{
   // first check for a single pid path (when not running multi-session)
   FilePath userStreamPidPath = session::local_streams::streamPath(
                          r_util::sessionScopePrefix(username) + ".pid");
   if (userStreamPidPath.exists())
   {
      if (readPid(userStreamPidPath) == pid)
         return userStreamPidPath.parent().childPath(userStreamPidPath.stem());
      else
         return FilePath();
   }
   // now scan the entire scopes directory for pid files
   else
   {
      FilePath sessionsDir = session::local_streams::streamPath(
                                    r_util::sessionScopesPrefix(username));

      FilePath streamPath;
      Error error = sessionsDir.childrenRecursive(
             boost::bind(streamForPidIterator, _2, pid, &streamPath));
      if (error)
         LOG_ERROR(error);
      return streamPath;
   }
}

void sendMethodToSession(
      boost::shared_ptr<core::http::AsyncConnection> pConnection,
      const std::string& username,
      const std::string& pid,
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

   // get the stream path
   FilePath streamPath = streamPathForPid(username, pid);
   if (streamPath.empty())
   {
      pConnection->response().setError(http::status::NotFound,
                                       "User Session Not Found");
      pConnection->writeResponse();
      return;
   }

   // send http request asynchronously to the session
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
                       pConnection->request().queryParamValue("pid"),
                       "suspend_session",
                       paramsJson);
}

void terminateSessionHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // no next-project param
   json::Array params;
   params.push_back("");

   // send abort method
   sendMethodToSession(pConnection,
                       pConnection->request().queryParamValue("username"),
                       pConnection->request().queryParamValue("pid"),
                       "abort",
                       params);
}

Error renderSessions(const core::http::Request& request, std::ostream& ostr)
{
   // sessions datatable (check privs to see what actions are available)
   std::map<std::string,std::string> vars;
   bool isSuperuser = admin::utils::isRequestFromSuperuser(request);
   bool canLogin = admin::utils::canLoginAsUser(request);
   vars["datatable"] = SessionsDataTable(isSuperuser,canLogin).tableHTML();
   return utils::renderTemplate("sessions.html", vars, ostr);
}

} // anonymous namespace

Error initializeSessionsPage()
{
   admin::addHandler("sessions-data-source", sessionsDataSourceHandler);
   admin::addHandler("suspend-session", suspendSessionHandler);
   admin::addHandler("terminate-session", terminateSessionHandler);

   admin::addPageHandler("sessions", renderSessions);

   return Success();
}

} // namespace sessions
} // namespace admin
} // namespace rstudio
