/*
 * ActiveSessions.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
 *
 */

#include <boost/algorithm/string.hpp>

#include <core/DateTime.hpp>
#include <core/Error.hpp>
#include <core/system/PosixSystem.hpp>

#include <server_core/sessions/ActiveSessions.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

namespace rstudio {
namespace server_core {
namespace sessions {

#define kSessionIdTag "rstudio-r-session-id"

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

std::string getLauncherSessionId(const json::Object& sessionObj)
{
   // get the session id from the job tags
   std::vector<std::string> tags;
   Error error = json::readObject(sessionObj, "tags", &tags);
   if (error)
   {
      LOG_ERROR(error);
      return std::string();
   }

   std::vector<std::string>::iterator iter = std::find_if(tags.begin(), tags.end(),
    [=](const std::string& tag)
    {
      return boost::starts_with(tag, kSessionIdTag);
    });

   if (iter == tags.end())
   {
      LOG_ERROR_MESSAGE("Could not find session id tag for session object: " + json::write(sessionObj));
      return std::string();
   }

   size_t colonPos = iter->find(':');
   if (colonPos == std::string::npos || colonPos == iter->size() - 1)
   {
      LOG_ERROR_MESSAGE("Invalid launcher session id tag " + (*iter) +
                        " for session object: " + json::write(sessionObj));
      return std::string();
   }

   return iter->substr(colonPos + 1);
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

Error getActiveLauncherSessions(boost::shared_ptr<http::AsyncConnection> pConnection,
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

   json::Array fields;
   fields.push_back("user");
   fields.push_back("submissionTime");
   fields.push_back("pid");
   fields.push_back("tags");
   params.push_back(fields);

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
      for (const json::Value& session : sessions)
      {
         const json::Object& sessionObj = session.get_obj();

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
                                                      "%Y-%m-%dT%H:%M:%S%FZ",
                                                      &info.startTime))
         {
            LOG_ERROR(Error(json::errc::ParseError, ERROR_LOCATION));
            onCompleted({});
         }

         info.sessionId = getLauncherSessionId(sessionObj);
         sessionInfos.push_back(info);
      }

      onCompleted(sessionInfos);
   };

   auto onError = [=](const Error& error)
   {
      LOG_ERROR(error);
      onCompleted({});
   };

   server_core::sessions::sendMethodToLocalServer(pConnection->ioService(),
                                                  "job_launcher_rpc/get_sessions",
                                                  params,
                                                  rpcKey,
                                                  onResponse,
                                                  onError);
   return Success();
}

Error getLauncherSessionUtilization(const std::string& sessionId,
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

   server_core::sessions::sendMethodToLocalServer(pConnection->ioService(),
                                                  "job_launcher_rpc/get_session_resource_utilization",
                                                  params,
                                                  rpcKey,
                                                  onResponse,
                                                  onError);

   return Success();
}

} // namespace sessions
} // namespace server_core
} // namespace rstudio
