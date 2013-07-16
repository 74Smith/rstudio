/*
 * Users.cpp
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

#include <admin/users/Users.hpp>

#include <algorithm>

#include <boost/bind.hpp>
#include <boost/format.hpp>
#include <boost/foreach.hpp>

#include <boost/date_time/gregorian/gregorian.hpp>

#include <boost/math/special_functions/fpclassify.hpp>

#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/system/System.hpp>

#include <monitor/events/EventDatabase.hpp>

#include <monitor/rrd/RRDGraph.hpp>

#include <admin/AdminOptions.hpp>
#include <admin/AdminUtils.hpp>

using namespace core;

namespace admin {
namespace users {

namespace {

struct UserQueryContext
{
   UserQueryContext()
      : unpairedSessionExitTime(boost::date_time::not_a_date_time)
   {
   }
   UserInfo userInfo;
   boost::posix_time::ptime unpairedSessionExitTime;
   PidType unpairedSessionPid;
};

typedef std::map<std::string,UserQueryContext> UserQueryContexts;

UserInfo userInfoFromContext(const UserQueryContexts::value_type& context)
{
   UserInfo userInfo = context.second.userInfo;
   userInfo.username = context.first;
   return userInfo;
}

bool usersQuery(int metricsDays,
                const monitor::Event& event,
                UserQueryContexts* pUserContexts)
{
   using namespace boost::posix_time;

   // get context (inserting if necessary)
   UserQueryContext& context = (*pUserContexts)[event.username()];

   // collect data based on session start
   if (event.id() == kSessionStartEvent)
   {
      // check if this is the most recent session for the user
      if (context.userInfo.lastSession.is_not_a_date_time())
         context.userInfo.lastSession = event.timestamp();

      // always update the oldest session
      context.userInfo.oldestSession = event.timestamp();

      // was this the start of a session we previously noted the exit of?
      // if so then add the session's duration
      if (!context.unpairedSessionExitTime.is_not_a_date_time() &&
          (context.unpairedSessionPid == event.pid()))
      {
         // add to total
         time_duration sessionTime =
               context.unpairedSessionExitTime - event.timestamp();
         context.userInfo.usage += sessionTime;

         // reset waiting for next session exit
         context.unpairedSessionExitTime = boost::date_time::not_a_date_time;
         context.unpairedSessionPid = -1;
      }
   }

   // detect only exits that occur in the specified interval
   time_duration window = minutes(metricsDays * 60 * 24);
   if ( event.timestamp() > (microsec_clock::universal_time() - window) )
   {
      // record exits for later pairing with starts
      if (event.id() == kSessionExitEvent)
      {
         context.unpairedSessionExitTime = event.timestamp();
         context.unpairedSessionPid = event.pid();
      }
      // offset idle time for suspends
      else if  (event.id() == kSessionSuspendEvent &&
                context.unpairedSessionPid == event.pid())
      {
         long suspendOffset = safe_convert::stringTo<long>(event.data(), 0);
         context.unpairedSessionExitTime -= minutes(suspendOffset);
      }
   }

   return true;
}


Error getMetricAverage(const monitor::rrd::RRDDumpOptions& options,
                       int *pObservations,
                       double* pAvg)
{
   using namespace date_time;
   using namespace safe_convert;
   using namespace monitor::rrd;
   using namespace boost::posix_time;

   // create RRDGraph (TODO: shared instance)
   RRDGraph graph(admin::options().rrdRrdtoolBinary(),
                  admin::options().rrdPath().absolutePath(),
                  &admin::utils::processSupervisor());

   // run it
   core::system::ProcessResult result;
   Error error = graph.dump(options, &result);
   if (error)
      return error;

   // parse the output
   std::vector<RRDDataSeries> data;
   error = parseDump(result.stdOut, &data);
   if (error)
      return error;

   // no series returned
   if (data.size() == 0)
   {
      *pObservations = 0;
      *pAvg = 0;
      return Success();
   }
   else if (data.size() != 1)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Unexpected additional data series in RRD file",
                         ERROR_LOCATION);
   }

   // average the values (ignoring NaN)
   *pObservations = 0;
   double total = 0;
   BOOST_FOREACH(const RRDData& v, data[0].data)
   {
      if (!boost::math::isnan(v.second))
      {
         // increment values
         (*pObservations)++;
         total += v.second;
      }
   }
   if (*pObservations > 0)
      *pAvg = total / *pObservations;
   else
      *pAvg = 0;

   return Success();
}

Error getMetricAverage(const std::string& username,
                       const std::string& rrd,
                       const std::string& value,
                       int days,
                       double* pAvg)
{
   using namespace date_time;
   using namespace safe_convert;
   using namespace monitor::rrd;
   using namespace boost::posix_time;

   // compute the rrd file we'll be accessing
   boost::format fmt("rsession.%1%.%2%");
   std::string userRRD = boost::str(fmt % username % rrd);

   // prepare a query to get today's stats in 5 minute intervals
   RRDDumpOptions opt;
   opt.step = 300;
   opt.start = "-1d";
   opt.end = "now";
   opt.data.push_back(RRDGraphData("DEF", value, userRRD, value, "AVERAGE"));
   opt.xports.push_back(RRDGraphXport(value));

   // run the query
   int observations;
   double average;
   Error error = getMetricAverage(opt, &observations, &average);
   if (error)
      return error;

   // assign the average
   *pAvg = average;

   return Success();
}

} // anonymous namespace

void getServerUsers(int metricsDays, std::vector<UserInfo>* pUsers)
{
   // get event db
   monitor::EventDatabase eventDB(admin::options().eventsPath());

   // run a query for user info
   UserQueryContexts contexts;
   eventDB.query(boost::bind(usersQuery, metricsDays, _1, &contexts));

   // create users from contexts
   std::transform(contexts.begin(),
                  contexts.end(),
                  std::back_inserter(*pUsers),
                  userInfoFromContext);

   // fill in memory and cpu stats
   BOOST_FOREACH(UserInfo& user, *pUsers)
   {
      Error error = getUserAverageMemory(user.username,
                                         metricsDays,
                                         &user.averageMemoryBytes);
      if (error)
         LOG_ERROR(error);

      error = getUserAverageCpuPercent(user.username,
                                       metricsDays,
                                       &user.averageCpuPercent);
      if (error)
         LOG_ERROR(error);
   }
}

Error getUserAverageMemory(const std::string& username,
                           int days,
                           double* pAvgMemory)
{
   return getMetricAverage(username,
                           "memory",
                           "rss",
                           days,
                           pAvgMemory);
}

Error getUserAverageCpuPercent(const std::string& username,
                               int days,
                               double* pAvgCpuPercent)
{
   return getMetricAverage(username,
                           "cpu.usage",
                           "usage",
                           days,
                           pAvgCpuPercent);
}

} // namesapce users
} // namespace admin



