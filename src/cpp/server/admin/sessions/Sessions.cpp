/*
 * Sessions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

#include <admin/sessions/Sessions.hpp>

#include <boost/bind.hpp>
#include <boost/regex.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/split.hpp>

#include <core/DateTime.hpp>
#include <core/Error.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/r_util/RSessionContext.hpp>
#include <core/system/Environment.hpp>

#include <monitor/metrics/ProcessInfo.hpp>
#include <monitor/metrics/Utilization.hpp>

#include <session/SessionPidToContext.hpp>

#include <admin/AdminOptions.hpp>
#include <admin/AdminUtils.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace admin {
namespace sessions {

using namespace monitor::metrics;
using namespace core;

Error getActiveSessions(boost::function<void(const std::vector<SessionInfo>&)> onCompleted)
{
   // get process info
   std::vector<ProcessInfo> processes = monitor::metrics::getActiveSessions();
   std::vector<SessionInfo> sessions;
   BOOST_FOREACH(const ProcessInfo& proc, processes)
   {
      SessionInfo sessionInfo;
      sessionInfo.pid = proc.pid();

      Error error = proc.creationTime(&sessionInfo.startTime);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      error = proc.username(&sessionInfo.username);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      CpuTimes cpuTimes;
      error = proc.cpuTimes(&cpuTimes);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }
      sessionInfo.cpu = cpuTimes.user + cpuTimes.system;

      error = proc.cpuPercent(boost::posix_time::milliseconds(50),
                              &sessionInfo.cpuPercent);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      MemoryInfo memInfo;
      error = proc.memoryInfo(&memInfo);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }
      sessionInfo.memory = memInfo.rss;

      error = proc.memoryPercent(&sessionInfo.memoryPercent);
      if (error)
      {
         ProcessInfo::logErrorIfNecessary(error, ERROR_LOCATION);
         continue;
      }

      std::vector<std::string> arguments = proc.arguments();
      getProcessArgument(arguments, "-p", &sessionInfo.project);
      getProcessArgument(arguments, "-s", &sessionInfo.sessionId);

      sessions.push_back(sessionInfo);
   }

   onCompleted(sessions);
   return Success();
}

Error getActiveSpawnerSessions(boost::shared_ptr<http::AsyncConnection> pConnection,
                               boost::function<void(const std::vector<SessionInfo>&)> onCompleted,
                               const std::string& rpcKey)
{
   json::Array params;
   params.push_back("running");
   params.push_back("*");

   auto onResponse = [=](const http::Response& response)
   {
      json::Value result;
      json::parse(response.body(), &result);

      if (result.type() != json::ObjectType)
      {
         LOG_WARNING_MESSAGE("Received invalid RPC response: " + json::write(result));
         onCompleted({});
      }

      json::Array sessions;
      Error error = json::readObject(result.get_obj(), "sessions", &sessions);
      if (error)
      {
         LOG_ERROR(error);
         onCompleted({});
      }

      std::vector<SessionInfo> sessionInfos;
      for (json::Value& session : sessions)
      {
         json::Object& sessionObj = session.get_obj();

         SessionInfo info;
         info.username = sessionObj["user"].get_str();
         info.pid = sessionObj["pid"].get_int();

         std::string startTime = sessionObj["submissionTime"].get_str();
         if (!date_time::parseUtcTimeFromFormatString(startTime,
                                                      "%Y-%m-%dT%H:%M:%S%F",
                                                      &info.startTime))
         {
            LOG_ERROR(Error(json::errc::ParseError, ERROR_LOCATION));
            onCompleted({});
         }

         std::string sessionId = sessionObj["name"].get_str();
         info.sessionId = sessionId.substr(sessionId.find(" ") + 1);

         sessionInfos.push_back(info);
      }

      onCompleted(sessionInfos);
   };

   auto onError = [=](const Error& error)
   {
      LOG_ERROR(error);
      onCompleted({});
   };

   session::sendMethodToLocalServer(pConnection,
                                    "spawner_rpc/get_sessions",
                                    params,
                                    rpcKey,
                                    onResponse,
                                    onError);
   return Success();
}


} // namesapce sessions
} // namespace admin
} // namespace rstudio
