/*
 * ActiveSessions.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include <server_core/sessions/ActiveSessions.hpp>

#include <boost/algorithm/string.hpp>

#include <core/DateTime.hpp>
#include <shared_core/Error.hpp>
#include <core/r_util/RSessionContext.hpp>
#include <core/system/PosixSystem.hpp>

#include <server_core/sessions/SessionPidToContext.hpp>
#include <server_core/launcher/LauncherConstants.hpp>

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
     pid_t pid = server_core::sessions::readSingleSessionPid(proc.getUsername());
     if (pid != proc.pid)
        return false;
   }
   else
   {
      // get the pid for this (multi) session
      // if the pid does not match that of this process, it is not an active session
      pid_t pid = server_core::sessions::findSessionPid(sessionId, proc.getUsername());
      if (pid != proc.pid)
         return false;
   }

   return true;
}

std::string getLauncherSessionId(const json::Object& sessionObj,
                                 const std::vector<std::string>& tags)
{
   std::vector<std::string>::const_iterator iter = std::find_if(tags.begin(), tags.end(),
    [=](const std::string& tag)
    {
      return boost::starts_with(tag, kSessionIdTag);
    });

   if (iter == tags.end())
   {
      LOG_ERROR_MESSAGE("Could not find session id tag for session object: " + sessionObj.write());
      return std::string();
   }

   size_t colonPos = iter->find(':');
   if (colonPos == std::string::npos || colonPos == iter->size() - 1)
   {
      LOG_ERROR_MESSAGE("Invalid launcher session id tag " + (*iter) +
                        " for session object: " + sessionObj.write());
      return std::string();
   }

   return iter->substr(colonPos + 1);
}

void getWorkbench(SessionInfo* pSession)
{
   if (pSession->sessionId.empty())
      pSession->workbench = kWorkbenchRStudio; // should never occur, but we default to the RStudio Workbench

   std::string projectId = pSession->sessionId.substr(pSession->sessionId.size() - 16, 8);
   std::string shortSessionId = pSession->sessionId.substr(pSession->sessionId.size() - 8);

   r_util::ProjectId pid(projectId);
   r_util::SessionScope scope = r_util::SessionScope::fromProjectId(pid, shortSessionId);
   pSession->workbench = scope.workbench();
}

} // anonymous namespace

Error getActiveSessions(std::vector<SessionInfo>* pSessions)
{
   std::vector<core::system::ProcessInfo> procs;

   LOG_DEBUG_MESSAGE("Begin getActiveSessions");

   // get all rsession processes, filtered by our filtering criteria
   Error error = core::system::processInfo("rsession", &procs, true, isActiveSession, false);
   if (error)
      return error;

   // fill in session info from proc info
   for (core::system::ProcessInfo& procInfo : procs)
   {
      SessionInfo info;
      info.pid = procInfo.pid;
      info.workbench = kWorkbenchRStudio; // only RStudio sessions can be launched locally

      Error error = procInfo.creationTime(&info.startTime);
      if (error)
      {
         LOG_ERROR(error);
         continue;
      }

      info.username = procInfo.getUsername();

      getProcessArgument(procInfo.arguments, "-p", &info.project);
      getProcessArgument(procInfo.arguments, "-s", &info.sessionId);

      pSessions->push_back(info);
   }

   LOG_DEBUG_MESSAGE("Result for getActiveSessions: " + std::to_string(procs.size()));

   return Success();
}

Error getActiveLauncherSessions(boost::shared_ptr<http::AsyncConnection> pConnection,
                                boost::function<void(const std::vector<SessionInfo>&)> onCompleted,
                                const std::string& rpcKey,
                                bool includePending)
{
   json::Array params;

   json::Array statuses;
   statuses.push_back(json::Value("running"));
   if (includePending)
      statuses.push_back(json::Value("pending"));
   params.push_back(statuses);

   json::Array fields;
   fields.push_back(json::Value("user"));
   fields.push_back(json::Value("submissionTime"));
   fields.push_back(json::Value("pid"));
   fields.push_back(json::Value("tags"));
   params.push_back(fields);

   params.push_back(json::Value("*"));

   auto onResponse = [=](const http::Response& response)
   {
      json::Value result;
      result.parse(response.body());

      if (!result.isObject())
      {
         LOG_WARNING_MESSAGE("Received invalid RPC response: " + result.write());
         onCompleted({});
      }

      json::Array sessions;
      Error error = json::readObject(result.getObject(), "sessions", sessions);
      if (error)
      {
         LOG_ERROR(error);
         onCompleted({});
      }

      std::vector<SessionInfo> sessionInfos;
      for (const json::Value& session : sessions)
      {
         const json::Object& sessionObj = session.getObject();

         SessionInfo info;

         std::string startTime;
         error = json::readObject(sessionObj,
                                  "user", info.username,
                                  "submissionTime", startTime);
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

         if (!date_time::parseUtcTimeFromIso8601String(startTime, &info.startTime))
         {
            LOG_ERROR(Error(json::errc::ParseError, ERROR_LOCATION));
            onCompleted({});
         }

         // get additional information from job tags
         std::vector<std::string> tags;
         error = json::readObject(sessionObj, "tags", tags);
         if (error)
         {
            info.sessionId = std::string();
            info.workbench = kWorkbenchRStudio;

            LOG_ERROR(error);
         }
         else
         {
            info.sessionId = getLauncherSessionId(sessionObj, tags);
            getWorkbench(&info);
         }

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
   params.push_back(json::Value(sessionId));
   params.push_back(json::Value(username));

   auto onResponse = [=](const http::Response& response)
   {
      json::Value result;
      result.parse(response.body());

      if (!result.isObject())
      {
         LOG_WARNING_MESSAGE("Received invalid RPC response: " + result.write());
         onUtilization(json::Object());
      }

      onUtilization(result.getObject());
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
