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

#include <core/Error.hpp>
#include <core/system/System.hpp>

#include <core/json/Json.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminUtils.hpp>

using namespace core;

namespace admin {
namespace pages {
namespace sessions {

namespace {

Error renderSessions(std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return utils::renderTemplate("pages/sessions.html", vars, ostr);
}


struct SessionInfo
{
   SessionInfo()
      : pid(-1),
        startTime(boost::date_time::not_a_date_time),
        cpuPercent(0),
        rssMemory(0),
        vmsMemory(0)
   {
   }

   bool emtpy() const { return username.empty(); }

   PidType pid;
   std::string username;
   boost::posix_time::ptime startTime;
   int cpuPercent;
   long rssMemory;
   long vmsMemory;
};


void sessionsDataSourceHandler(
         boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   // alias request and response
   const core::http::Request& request = pConnection->request();
   core::http::Response* pResponse = &pConnection->response();


   int sEcho = request.queryParamValue<int>("sEcho", 0);

   // build data to return
   json::Object dataJson;
   dataJson["iTotalRecords"] = 2;
   dataJson["iTotalDisplayRecords"] = 2;
   dataJson["sEcho"] = sEcho;
   json::Array rowsJson;

   json::Object rowJson;
   rowJson["0"] = "user1";
   rowJson["1"] = "2 hrs";
   rowJson["2"] = "12 %";
   rowJson["3"] = "1.2";
   rowsJson.push_back(rowJson);

   rowJson["0"] = "user2";
   rowJson["1"] = "3 hrs";
   rowJson["2"] = "34 %";
   rowJson["3"] = "4.5";
   rowsJson.push_back(rowJson);

   dataJson["aaData"] = rowsJson;
   std::stringstream str;
   json::write(dataJson, str);

   // set response
   pResponse->setNoCacheHeaders();
   pResponse->setContentType("application/json");
   pResponse->setBody(str);
   pConnection->writeResponse();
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
