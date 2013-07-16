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
#include <core/FileInfo.hpp>
#include <core/SafeConvert.hpp>
#include <core/PerformanceTimer.hpp>
#include <core/system/System.hpp>

#include <monitor/events/EventDatabase.hpp>

#include <monitor/rrd/RRDGraph.hpp>

#include <admin/AdminOptions.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminRouter.hpp>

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


class MetricCache : boost::noncopyable
{
public:
   bool lookup(const FileInfo& rrdFile, const std::string& value, double* pAvg)
   {
      // lookup by path and value
      Entries::iterator it = find(rrdFile.absolutePath(), value);
      if (it != entries_.end())
      {
         // check the timestamp
         if (it->rrdFile == rrdFile)
         {
            *pAvg = it->average;
            return true;
         }
         else
         {
            return false;
         }
      }
      else
      {
         return false;
      }
   }

   void insert(const FileInfo& rrdFile, const std::string& value, double avg)
   {
      // create entry to insert
      Entry entry(rrdFile, value, avg);

      // update existing if possible
      Entries::iterator it = find(rrdFile.absolutePath(), value);
      if (it != entries_.end())
         *it = entry;
      else
         entries_.push_back(entry);
   }

private:
   struct Entry
   {
      Entry() : average(0) {}
      Entry(const FileInfo& rrdFile, const std::string& value, double average)
         : rrdFile(rrdFile), value(value), average(average)
      {
      }

      bool empty() const { return rrdFile.empty(); }

      FileInfo rrdFile;
      std::string value;
      double average;
   };
   typedef std::vector<Entry> Entries;

   Entries::iterator find(const std::string& rrdFilePath,
                          const std::string& value)
   {
      for (Entries::iterator it = entries_.begin(); it != entries_.end(); ++it)
      {
         if (it->rrdFile.absolutePath() == rrdFilePath &&
             it->value == value)
         {
            return it;
         }
      }
      return entries_.end();
   }

private:
   Entries entries_;
};

Error getMetricAverage(const std::string& username,
                       const std::string& rrd,
                       const std::string& value,
                       double* pAverage)
{
   using namespace date_time;
   using namespace safe_convert;
   using namespace monitor::rrd;
   using namespace boost::posix_time;

   // static metric cache
   static MetricCache s_metricCache;

   // compute the rrd we'll be accessing
   boost::format fmt("rsession.%1%.%2%");
   std::string userRRD = boost::str(fmt % username % rrd);

   // compute the path to the rrd file and get it's file info
   // (used for cache lookups)
   FileInfo rrdFileInfo(options().rrdPath().childPath(userRRD + ".rrd"));

   // check the cache
   if (s_metricCache.lookup(rrdFileInfo, value, pAverage))
      return Success();

   // prepare a query to get the previous (days-1) stats in one day
   // intervals (skip today because it's not archived yet, we'll
   // extract it separately in 5-minute intervals)
   RRDDumpOptions opt;
   int days = options().monitorMinuteArchiveDays();
   opt.start = "-" + numberToString(days) + "d";
   const int kMinutesPerDay = 1440;
   const int kMinutesSampleRate = 60;
   opt.maxrows = days * kMinutesPerDay / kMinutesSampleRate;
   opt.data.push_back(RRDGraphData("DEF", value, userRRD, value, "AVERAGE"));
   opt.xports.push_back(RRDGraphXport(value));

   // run it
   core::system::ProcessResult result;
   Error error = utils::rrdGraph().dump(opt, &result);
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
      *pAverage = 0;
      return Success();
   }
   // more than one returned (unexpected, should never happen)
   else if (data.size() != 1)
   {
      return systemError(boost::system::errc::protocol_error,
                         "Unexpected additional data series in RRD file",
                         ERROR_LOCATION);
   }

   // average the values (ignoring NaN)
   int observations = 0;
   double total = 0;
   BOOST_FOREACH(const RRDData& v, data[0].data)
   {
      if (!boost::math::isnan(v.second))
      {
         // increment values
         observations++;
         total += v.second;
      }
   }
   if (observations > 0)
      *pAverage = total / observations;
   else
      *pAverage = 0;

   // insert into the cache
   s_metricCache.insert(rrdFileInfo, value, *pAverage);

   return Success();
}

void getServerUsersWithoutMetrics(std::vector<UserInfo>* pUsers)
{
   // get event db
   monitor::EventDatabase eventDB(admin::options().eventsPath());

   // run a query for user info
   UserQueryContexts contexts;
   eventDB.query(boost::bind(usersQuery,
         admin::options().monitorMinuteArchiveDays(), _1, &contexts));

   // create users from contexts
   std::transform(contexts.begin(),
                  contexts.end(),
                  std::back_inserter(*pUsers),
                  userInfoFromContext);
}

void addMetricsForUser(UserInfo& user)
{
   Error error = getUserAverageMemory(user.username,
                                      &user.averageMemoryBytes);
   if (error)
      LOG_ERROR(error);

   error = getUserAverageCpuPercent(user.username,
                                    &user.averageCpuPercent);
   if (error)
      LOG_ERROR(error);
}


bool primeMetricsForNextUser(boost::shared_ptr<std::vector<UserInfo> > pUsers)
{
   // terminate if we are empty
   if (pUsers->empty())
      return false;

   // prime metrics then remove user
   addMetricsForUser(pUsers->back());
   pUsers->pop_back();

   return !pUsers->empty();
}

} // anonymous namespace

void getServerUsers(std::vector<UserInfo>* pUsers)
{
   getServerUsersWithoutMetrics(pUsers);
   std::for_each(pUsers->begin(), pUsers->end(), addMetricsForUser);
}

Error getUserAverageMemory(const std::string& username, double* pAvgMemory)
{
   return getMetricAverage(username, "memory", "rss", pAvgMemory);
}

Error getUserAverageCpuPercent(const std::string& username,
                               double* pAvgCpuPercent)
{
   return getMetricAverage(username, "cpu.usage", "usage", pAvgCpuPercent);
}

Error initialize()
{
   // get all known users
   using boost::shared_ptr;
   shared_ptr<std::vector<UserInfo> > pUsers(new std::vector<UserInfo>());
   getServerUsersWithoutMetrics(pUsers.get());

   // prime metrics cache (one user every 100ms)
   admin::schedulePeriodicWork(boost::posix_time::milliseconds(100),
                               boost::bind(primeMetricsForNextUser, pUsers));

   return Success();
}

} // namesapce users
} // namespace admin



