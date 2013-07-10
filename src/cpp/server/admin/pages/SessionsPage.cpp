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
   explicit SessionsDataSource(bool isSuperuser)
      : utils::TableDataSource<SessionInfo>(
           "sessions",
           50,
           columns(isSuperuser),
           "t<'row-fluid'<'span4'l><'span4'r><'span4'p>>"),
        isSuperuser_(isSuperuser)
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
      if (isSuperuser_)
         entryJson["6"] = actionsHTML(row.username);
      return entryJson;
   }

   static std::vector<utils::TableColumn> columns(bool isSuperuser)
   {
      using namespace admin::utils;
      std::vector<TableColumn> cols;
      cols.push_back(TableColumn("Pid"));
      cols.push_back(TableColumn("Username"));
      cols.push_back(TableColumn("CPU Time", kColumnAlignRight));
      cols.push_back(TableColumn("CPU %", kColumnAlignRight));
      cols.push_back(TableColumn("Mem", kColumnAlignRight));
      cols.push_back(TableColumn("Mem %", kColumnAlignRight));
      if (isSuperuser)
         cols.push_back(TableColumn("Actions", kColumnAlignRight));
      return cols;
   }

   std::string actionsHTML(const std::string& username) const
   {
      std::ostringstream ostr;
      ostr << makeButton("icon-download-alt",
                         "Suspend the session",
                         "Suspend",
                         username)
           << "&nbsp;"
           << makeButton("icon-off",
                         "Forcibly terminate the session",
                         "Terminate",
                         username);

      if (admin::options().canLoginAsUser())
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
      boost::format fmt("<a class='btn btn-mini' title='%1%'"
                        "   onclick=\"doSession%2%('%3%'); return false;\">"
                        "     <i class='%4% session-action-icon'></i>"
                        "</a>");
      return boost::str(fmt % title % action % username % icon);
   }

private:
   bool isSuperuser_;
};

typedef std::vector<SessionInfo> Sessions;

Error renderSessions(const core::http::Request& request,
                     std::ostream& ostr,
                     boost::shared_ptr<Sessions> pSessionsCache)
{
   // purge the sessions cache
   pSessionsCache->clear();

   // check for superuser
   bool isSuperuser = admin::utils::isRequestFromSuperuser(request);

   std::map<std::string,std::string> vars;
   vars["datatable"] = SessionsDataSource(isSuperuser).tableHTML();
   return utils::renderTemplate("pages/sessions.html", vars, ostr);
}

void onActiveSessionsCompleted(
      const std::vector<SessionInfo>& sessions,
      bool isSuperuser,
      boost::shared_ptr<Sessions> pSessionsCache,
      boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // populate the cache
   *pSessionsCache = sessions;

   // write response
   SessionsDataSource(isSuperuser).handleRequest(pConnection->request(),
                                                 sessions,
                                                 &pConnection->response());
   pConnection->writeResponse();
}


void sessionsDataSourceHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection,
         boost::shared_ptr<Sessions> pSessionsCache)
{
   // check for superuser
   bool isSuperuser = admin::utils::isRequestFromSuperuser(
                                                pConnection->request());

   // first check the cache
   if (!pSessionsCache->empty())
   {
      SessionsDataSource(isSuperuser).handleRequest(pConnection->request(),
                                                    *pSessionsCache,
                                                    &pConnection->response());
   }
   // interrogate the system
   else
   {
      Error error = getActiveSessions(
               boost::bind(onActiveSessionsCompleted,
                           _1, isSuperuser, pSessionsCache, pConnection));
      if (error)
         pConnection->writeError(error);
   }
}


} // anonymous namespace

Error initialize()
{
   // create sessions cache (purged on page load)
   boost::shared_ptr<Sessions> pSessionsCache = boost::make_shared<Sessions>();

   // handler for sessions data source
   admin::addHandler("sessions-data-source",
                boost::bind(sessionsDataSourceHandler, _1, pSessionsCache));

   admin::addPageHandler("sessions", boost::bind(renderSessions,
                                                 _1, _2, pSessionsCache));

   return Success();
}

} // namespace sessions
} // namespace pages
} // namespace admin
