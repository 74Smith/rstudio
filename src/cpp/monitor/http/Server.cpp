/*
 * Server.cpp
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

#include <monitor/http/Server.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <core/system/PosixUser.hpp>

#include <monitor/metrics/Metric.hpp>

#include "Constants.hpp"

using namespace core;

namespace monitor {
namespace http {

namespace {

bool executeWork(boost::function<void()> work)
{
   work();
   return true;
}


} // anonymous namespace
   

// add some work to perform periodically
void Server::addPeriodicWork(const boost::function<void()>& work,
                             boost::posix_time::time_duration interval)
{
   boost::shared_ptr<ScheduledCommand>
      pCommand(new PeriodicCommand(interval, boost::bind(executeWork, work)));
   httpServer_.addScheduledCommand(pCommand);
}

// run the server
Error Server::run()
{
   // set permitted user based on current user
   core::system::user::User user;
   Error error = currentUser(&user);
   if (error)
      return error;
   permittedUser_ = user.userId;

   // initialize the local stream
   error = httpServer_.init(localStreamPath_);
   if (error)
      return error;

   // add handlers
   httpServer_.addBlockingHandler(kMonitorLogMetric,
                                  boost::bind(&Server::logMetricHandler,
                                              this, _1, _2));

   // run the server
   return httpServer_.runSingleThreaded();
}

void Server::logMetricHandler(const core::http::Request& request,
                              core::http::Response* pResponse)
{
   // validate userid of requestor
   if (request.remoteUid() != permittedUser_)
   {
      pResponse->setError(core::http::status::Forbidden,
                          "User not permitted");
      return;
   }

   // read the metric
   metrics::Metric metric;
   Error error = monitor::metrics::metricFromJson(request.body(), &metric);
   if (error)
   {
      pResponse->setError(error);
      return;
   }

   // pass it off to the metric handler
   metricHandler_(metric);

   // return success
   pResponse->setStatusCode(core::http::status::Ok);
}

} // namespace http
} // namespace monitor

