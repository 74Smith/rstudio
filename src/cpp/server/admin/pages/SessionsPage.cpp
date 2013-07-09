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

#include <boost/algorithm/string/predicate.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>

#include <core/system/System.hpp>

#include <core/json/Json.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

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
   SessionsDataSource()
      : utils::TableDataSource<SessionInfo>("sessions", 25, columns())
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
      json::Object entryJson;
      entryJson["0"] = formatNumber(row.pid);
      entryJson["1"] = formatString(row.username);
      entryJson["2"] = formatSeconds(row.cpu);
      entryJson["3"] = formatPercent(row.cpuPercent);
      entryJson["4"] = formatMB(row.memory);
      entryJson["5"] = formatPercent(row.memoryPercent);
      return entryJson;
   }

   static std::vector<utils::TableColumn> columns()
   {
      using namespace admin::utils;
      std::vector<TableColumn> cols;
      cols.push_back(TableColumn("Pid"));
      cols.push_back(TableColumn("Username"));
      cols.push_back(TableColumn("CPU Time", kColumnAlightRight));
      cols.push_back(TableColumn("CPU %", kColumnAlightRight));
      cols.push_back(TableColumn("Memory", kColumnAlightRight));
      cols.push_back(TableColumn("Memory %", kColumnAlightRight));
      return cols;
   }


};


Error renderSessions(std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   vars["datatable"] = SessionsDataSource().tableHTML();
   return utils::renderTemplate("pages/sessions.html", vars, ostr);
}


void onActiveSessionsCompleted(
      const std::vector<SessionInfo>& sessions,
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   SessionsDataSource().handleRequest(pConnection->request(),
                                      sessions,
                                      &pConnection->response());
   pConnection->writeResponse();
}


void sessionsDataSourceHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   Error error = getActiveSessions(
                     boost::bind(onActiveSessionsCompleted, _1, pConnection));
   if (error)
      pConnection->writeError(error);
}


} // anonymous namespace

Error initialize()
{
   // handler for sessions data source
   admin::addHandler("sessions-data-source",
                     boost::bind(sessionsDataSourceHandler, _1));

   admin::addPageHandler("sessions", renderSessions);

   return Success();
}

} // namespace sessions
} // namespace pages
} // namespace admin
