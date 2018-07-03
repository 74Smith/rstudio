/*
 * ActiveSessions.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
 *
 */

#include <core/DateTime.hpp>
#include <core/Error.hpp>
#include <core/system/PosixSystem.hpp>

#include <server_core/sessions/ActiveSessions.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

namespace rstudio {
namespace server_core {
namespace sessions {

using namespace core;

namespace {

bool getProcessArgument(const std::vector<std::string>& args,
                        const std::string& whichArg,
                        std::string *pOutValue)
{
   if (args.empty() || whichArg.empty() || !pOutValue)
      return false;

   for (size_t i = 0; i < args.size(); ++i)
   {
      if (args.at(i) == whichArg)
      {
         // the value that we seek should be in the next array element
         if (i + 1 < args.size())
         {
            *pOutValue = args.at(i+1);
            return true;
         }
      }
   }

   return false;
}

bool isActiveSession(const core::system::ProcessInfo& proc)
{
   // filter out processes that are not rsession
   if (proc.exe != "rsession")
      return false;

   // filter out zombies, indicating that the process has terminated
   // but its parent has not waited on it for some reason
   if (proc.state == "Z")
      return false;

   // filter out child/derivative sessions
   std::vector<std::string> arguments = proc.arguments;
   std::string sessionId;
   bool success = getProcessArgument(arguments, "-s", &sessionId);

   if (!success)
   {
      // could not get project or session value
      // this should only occur in single session mode as the session
      // is not started with a session id or project id
      // this process is only an active session if the pids match
     pid_t pid = server_core::sessions::readSingleSessionPid(proc.username);
     if (pid != proc.pid)
        return false;
   }
   else
   {
      // get the pid for this (multi) session
      // if the pid does not match that of this process, it is not an active session
      pid_t pid = server_core::sessions::findSessionPid(sessionId, proc.username);
      if (pid != proc.pid)
         return false;
   }

   return true;
}

} // anonymous namespace

Error getActiveSessions(std::vector<SessionInfo>* pSessions)
{
   std::vector<core::system::ProcessInfo> procs;

   // get all rsession processes, filtered by our filtering criteria
   Error error = core::system::processInfo("rsession", &procs, true, isActiveSession);
   if (error)
      return error;

   // fill in session info from proc info
   for (const core::system::ProcessInfo& procInfo : procs)
   {
      SessionInfo info;
      info.pid = procInfo.pid;

      Error error = procInfo.creationTime(&info.startTime);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      info.username = procInfo.username;

      getProcessArgument(procInfo.arguments, "-p", &info.project);
      getProcessArgument(procInfo.arguments, "-s", &info.sessionId);

      pSessions->push_back(info);
   }

   return Success();
}

Error getActiveSpawnerSessions(boost::shared_ptr<http::AsyncConnection> pConnection,
                               boost::function<void(const std::vector<SessionInfo>&)> onCompleted,
                               const std::string& rpcKey,
                               bool includePending)
{
   json::Array params;

   json::Array statuses;
   statuses.push_back("running");
   if (includePending)
      statuses.push_back("pending");

   params.push_back(statuses);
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

         std::string startTime;
         error = json::readObject(sessionObj,
                                  "user", &info.username,
                                  "submissionTime", &startTime);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }

         error = json::getOptionalParam(sessionObj, "pid", -1, &info.pid);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }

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

   server_core::sessions::sendMethodToLocalServer(pConnection,
                                                  "spawner_rpc/get_sessions",
                                                  params,
                                                  rpcKey,
                                                  onResponse,
                                                  onError);
   return Success();
}

Error getSpawnerSessionUtilization(const std::string& sessionId,
                                   const std::string& username,
                                   boost::shared_ptr<http::AsyncConnection> pConnection,
                                   boost::function<void(const json::Object&)> onUtilization,
                                   const std::string& rpcKey)
{
   json::Array params;
   params.push_back(sessionId);
   params.push_back(username);

   auto onResponse = [=](const http::Response& response)
   {
      json::Value result;
      json::parse(response.body(), &result);

      if (result.type() != json::ObjectType)
      {
         LOG_WARNING_MESSAGE("Received invalid RPC response: " + json::write(result));
         onUtilization(json::Object());
      }

      onUtilization(result.get_obj());
   };

   auto onError = [=](const Error& error)
   {
      LOG_ERROR(error);
      onUtilization(json::Object());
   };

   server_core::sessions::sendMethodToLocalServer(pConnection,
                                                  "spawner_rpc/get_session_resource_utilization",
                                                  params,
                                                  rpcKey,
                                                  onResponse,
                                                  onError);

   return Success();
}

} // namespace sessions
} // namespace server_core
} // namespace rstudio
