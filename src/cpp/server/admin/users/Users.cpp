/*
 * Users.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <admin/users/Users.hpp>

#include <algorithm>

#include <boost/bind/bind.hpp>
#include <boost/format.hpp>
#include <boost/foreach.hpp>

#include <boost/date_time/gregorian/gregorian.hpp>

#include <boost/math/special_functions/fpclassify.hpp>

#include <shared_core/Error.hpp>
#include <core/FileInfo.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/PerformanceTimer.hpp>
#include <core/system/System.hpp>

#include <monitor/events/EventDatabase.hpp>

#include <monitor/rrd/RRDGraph.hpp>

#include <admin/AdminOptions.hpp>
#include <admin/AdminUtils.hpp>
#include <admin/AdminRouter.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace admin {
namespace users {

namespace {

struct UnpairedSession
{
   UnpairedSession()
      : pid(-1),
        exitTime(boost::date_time::not_a_date_time)
   {
   }

   UnpairedSession(PidType pid, boost::posix_time::ptime exitTime)
      : pid(pid), exitTime(exitTime)
   {
   }

   bool empty() const { return exitTime.is_not_a_date_time(); }

   PidType pid;
   boost::posix_time::ptime exitTime;
};

struct UserQueryContext
{
   UserQueryContext()
   {
   }
   UserInfo userInfo;
   std::map<PidType,UnpairedSession> unpairedSessions;
};


typedef std::map<std::string,UserQueryContext> UserQueryContexts;

UserInfo userInfoFromContext(const UserQueryContexts::value_type& context)
{
   UserInfo userInfo;
   if (!context.second.userInfo.noSessions())
   {
      userInfo = context.second.userInfo;
      userInfo.username = context.first;
   }

   userInfo.status = "Active";
   return userInfo;
}

void collectSessionTerminationEvent(const monitor::Event& event,
                                    UnpairedSession* pUnpairedSession)
{
   using namespace boost::posix_time;

   if (event.id() == kSessionExitEvent)
   {
      pUnpairedSession->exitTime = event.timestamp();
      pUnpairedSession->pid = event.pid();
   }

   // offset idle time for suspends
   else if (event.id() == kSessionSuspendEvent &&
            pUnpairedSession->pid == event.pid())
   {
      long suspendOffset = safe_convert::stringTo<long>(event.data(), 0);
      pUnpairedSession->exitTime -= minutes(suspendOffset);
   }
}

bool usersQuery(int metricsDays,
                const monitor::Event& event,
                UserQueryContexts* pUserContexts)
{
   using namespace boost::posix_time;

   // only scan for the specified window
   time_duration window = minutes(metricsDays * 60 * 24);
   if (event.timestamp() < (microsec_clock::universal_time() - window))
      return false;

   // get context (inserting if necessary)
   UserQueryContext& context = (*pUserContexts)[event.username()];

   // get reference to unpaired session for this pid
   UnpairedSession& unpairedSession = context.unpairedSessions[event.pid()];

   // accumulate usage when we see session start
   if (event.id() == kSessionStartEvent)
   {
      // check if this is the most recent session for the user
      if (context.userInfo.lastSession.is_not_a_date_time())
         context.userInfo.lastSession = event.timestamp();

      // was this the start of a session we previously noted the exit of?
      // if so then add the session's duration
      if (!unpairedSession.exitTime.is_not_a_date_time() &&
          (unpairedSession.pid == event.pid()))
      {
         // add to total
         time_duration sessionTime =
               unpairedSession.exitTime - event.timestamp();
         context.userInfo.usage += sessionTime;

         // remvoe the unpaired session since we're done with it
         context.unpairedSessions.erase(event.pid());
      }
   }

   // record exits for later pairing with starts
   else if (event.id() == kSessionExitEvent ||
            event.id() == kSessionSuspendEvent)
   {

      collectSessionTerminationEvent(event, &unpairedSession);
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

   // compute the path to the rrd file
   FilePath rrdFilePath = options().rrdPath().completeChildPath(userRRD + ".rrd");

   // if it doesn't exist then we return 0
   if (!rrdFilePath.exists())
   {
      *pAverage = 0;
      return Success();
   }

   // get the file info and check the cache
   FileInfo rrdFileInfo(rrdFilePath);
   if (s_metricCache.lookup(rrdFileInfo, value, pAverage))
      return Success();

   // prepare a query
   RRDDumpOptions opt;
   int days = options().monitorMinuteArchiveDays();
   opt.start = "-" + numberToString(days) + "d";
   const int kMinutesPerDay = 1440;
   const int kMinutesSampleRate = 5;
   opt.maxrows = days * kMinutesPerDay / kMinutesSampleRate;
   opt.data.push_back(RRDGraphData("DEF", value, userRRD, value, "AVERAGE"));
   opt.xports.push_back(RRDGraphXport(value));

   // run it
   core::system::ProcessResult result;
   Error error = utils::rrdGraph().dump(opt, &result);
   if (error)
   {
      error.addProperty("rrd", rrdFilePath);
      return error;
   }

   // parse the output
   std::vector<RRDDataSeries> data;
   error = parseDump(result.stdOut, &data);
   if (error)
   {
      error.addProperty("rrd", rrdFilePath);
      return error;
   }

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
   BOOST_FOREACH(const UserQueryContexts::value_type& context, contexts)
   {
      UserInfo userInfo = userInfoFromContext(context);
      if (!userInfo.empty())
         pUsers->push_back(userInfo);
   }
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

bool eventHistoryQuery(int days,
                       const std::string& username,
                       const monitor::Event& event,
                       UnpairedSession* pUnpairedSession,
                       std::vector<UserEvent>* pEvents)
{
   using namespace boost::posix_time;

   // only scan for the specified window
   time_duration window = minutes(days * 60 * 24);
   if (event.timestamp() < (microsec_clock::universal_time() - window))
      return false;

   // only this username
   if (event.username() == username)
   {
      switch(event.id())
      {
         case kAuthLoginEvent:
            pEvents->push_back(UserEvent(UserEvent::kLogin,
                                         event.timestamp()));
            break;

         case kAuthLogoutEvent:
            pEvents->push_back(UserEvent(UserEvent::kLogout,
                                         event.timestamp()));
            break;

         case kSessionStartEvent:
            if (!pUnpairedSession->empty() &&
                (pUnpairedSession->pid == event.pid()))
            {
               pEvents->push_back(UserEvent(UserEvent::kSession,
                                            event.timestamp(),
                                            pUnpairedSession->exitTime));
               *pUnpairedSession = UnpairedSession();
            }
            break;

         case kSessionExitEvent:
         case kSessionSuspendEvent:
            collectSessionTerminationEvent(event, pUnpairedSession);
            break;
      }
   }

   return true;
}

void getUserEventHistory(const std::string& username,
                         std::vector<UserEvent>* pEvents)
{
   // get event db
   monitor::EventDatabase eventDB(admin::options().eventsPath());

   // run the query
   UnpairedSession unpairedSession;
   eventDB.query(boost::bind(eventHistoryQuery,
         admin::options().monitorMinuteArchiveDays(),
         username,
         _1,
         &unpairedSession,
         pEvents));
}

} // anonymous namespace

void getUserData(const std::string& username, UserData* pData)
{
   // first get event history
   getUserEventHistory(username, &(pData->events));

   // populate user info from history
   pData->info.username = username;
   BOOST_FOREACH(const UserEvent& event, pData->events)
   {
      if (event.type == UserEvent::kSession)
      {
         pData->info.lastSession = event.startTime;
         pData->info.usage += (event.endTime - event.startTime);
      }
   }

   // add rrd metrics
   addMetricsForUser(pData->info);
}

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

   // prime metrics cache (a user takes 100-200 ms so do one every second)
   admin::schedulePeriodicWork(boost::posix_time::milliseconds(1000),
                               boost::bind(primeMetricsForNextUser, pUsers));

   return Success();
}

} // namesapce users
} // namespace admin
} // namespace rstudio



