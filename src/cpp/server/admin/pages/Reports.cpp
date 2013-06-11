/*
 * Reports.cpp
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

#include "Reports.hpp"

#include <iostream>

#include <core/Error.hpp>

#include <core/system/Process.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <admin/AdminRouter.hpp>
#include <admin/AdminTemplates.hpp>
#include <admin/AdminOptions.hpp>

#include <monitor/rrd/RRDGraph.hpp>

using namespace core;
using namespace monitor;

namespace admin {
namespace pages {
namespace reports {

namespace {

Error renderOverviewPage(std::ostream& ostr)
{
   std::map<std::string,std::string> vars;
   return admin::renderTemplate("pages/reports/overview.html", vars, ostr);
}

void handleRrdGraphRequest(const http::Request& request,
                           http::Response* pResponse)
{
   // build arguments to rrd call
   std::vector<std::string> args; 

   // options for rrd call
   core::system::ProcessOptions options;
   options.workingDir = FilePath(admin::options().rrdPath());


   // run rrd and capture output
   core::system::ProcessResult result;
   Error error = core::system::runProgram(admin::options().rrdRrdtoolBinary(),
                                          args, "", options, &result);
   if (error)
   {
      pResponse->setError(error);
   }
   else if (result.exitStatus != EXIT_SUCCESS)
   {
      pResponse->setError(http::status::InternalServerError, result.stdErr);
   }
   else
   {
      pResponse->setNoCacheHeaders();
      pResponse->setContentType("image/png");
      pResponse->setBody(result.stdOut);
   }
}

} // anonymous namespace

Error initialize()
{
   // REST endpoints
   admin::addBlockingHandler("rrd_graph", handleRrdGraphRequest);

   // page handlers for reports
   admin::addPageHandler("reports-overview", renderOverviewPage);

   return Success();
}

} // namespace reports
} // namespace pages
} // namespace admin
