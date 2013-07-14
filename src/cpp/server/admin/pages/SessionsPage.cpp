/*
 * SessionsPage.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include "SessionsPage.hpp"

#include <iostream>

#include <boost/make_shared.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/System.hpp>

#include <core/json/Json.hpp>

#include <core/http/LocalStreamAsyncClient.hpp>

#include <session/SessionLocalStreams.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminOptions.hpp>

#include <admin/utils/TableDataSource.hpp>
#include <admin/sessions/Sessions.hpp>

using namespace core;
using namespace admin::sessions;

namespace admin {
namespace pages {
namespace sessions {

namespace {

class SessionsDataSource : public utils::TableDataSource<SessionInfo>
{
public:
   SessionsDataSource(bool isSuperuser, bool canLoginAsUser)
      : utils::TableDataSource<SessionInfo>(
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
      cols.push_back(Column("Duration", "", compareDuration));
      cols.push_back(Column("CPU Time", kColumnAlignCenter, compareCpuTime));
      cols.push_back(Column("CPU %", kColumnAlignCenter, compareCpuPercent));
      cols.push_back(Column("Mem", kColumnAlignCenter, compareMem));
      cols.push_back(Column("Mem %", kColumnAlignCenter, compareMemPercent));
      if (isSuperuser)
         cols.push_back(Column("Actions", kColumnAlignCenter));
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
      std::ostringstream ostr;
      ostr << makeButton("icon-download-alt",
                         "Suspend the session",
                         "Suspend",
                         username)
           << "&nbsp;"
           << makeButton("icon-ban-circle",
                         "Forcibly terminate the session",
                         "Terminate",
                         username);

      if (canLoginAsUser_)
      {
           ostr << "&nbsp;&nbsp;"
                << makeButton("icon-signin",
                              "Login as user and join session",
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

Error renderSessions(const core::http::Request& request,
                     std::ostream& ostr)
{
   // check for privs
   bool isSuperuser = admin::utils::isRequestFromSuperuser(request);
   bool canLogin = admin::utils::canLoginAsUser(request);

   std::map<std::string,std::string> vars;
   vars["datatable"] = SessionsDataSource(isSuperuser,canLogin).tableHTML();
   return utils::renderTemplate("pages/sessions.html", vars, ostr);
}

void onActiveSessionsCompleted(
      const std::vector<SessionInfo>& sessions,
      bool isSuperuser,
      bool canLoginAsUser,
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   SessionsDataSource ds(isSuperuser, canLoginAsUser);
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

} // anonymous namespace

Error initialize()
{
   admin::addHandler("sessions-data-source", sessionsDataSourceHandler);
   admin::addHandler("suspend-session", suspendSessionHandler);
   admin::addHandler("terminate-session", terminateSessionHandler);

   admin::addPageHandler("sessions", renderSessions);

   return Success();
}

} // namespace sessions
} // namespace pages
} // namespace admin
