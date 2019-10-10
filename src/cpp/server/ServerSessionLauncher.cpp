/*
 * ServerSessionLauncher.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include "ServerSessionLauncher.hpp"

#include <queue>

#include <core/Thread.hpp>
#include <server_core/SecureDictionary.hpp>

#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>

#include <core/activation/Activation.hpp>
#include <core/http/Cookie.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/TcpIpAsyncClient.hpp>

#include <core/system/Crypto.hpp>

#include <server_core/http/SecureCookie.hpp>
#include <server_core/sessions/ActiveSessions.hpp>
#include <server_core/launcher/LauncherConstants.hpp>

#include <monitor/MonitorConstants.hpp>

#include <server/ServerLicense.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPasswordManager.hpp>
#include <server/ServerErrorCategory.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>

#include <server/ServerSessionManager.hpp>

#include <session/SessionOptionsOverlay.hpp>

#include "ServerPAMAuth.hpp"
#include "ServerJobLauncher.hpp"
#include "ServerSessionRpc.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace session_launcher {

namespace {

boost::mutex s_licenseMutex;
int32_t s_pendingLaunchCount = 0;
std::map<std::string, int32_t> s_pendingUserLaunchCount;

bool usePamSessions()
{
   return getServerBoolOption(kAuthPamSessionsEnabled) &&
          server::license::isProfessionalEdition();
}

bool useJobLauncher()
{
   return getServerBoolOption(kLauncherSessionsEnabled) &&
          activation::launcherEnabled();
}

bool launcherSsl()
{
   return getServerBoolOption(kLauncherUseSsl) &&
         server::license::isProfessionalEdition();
}

void removePendingUserLaunch(const std::string& username)
{
   auto iter = s_pendingUserLaunchCount.find(username);
   if (iter == s_pendingUserLaunchCount.end())
      return;

   int32_t& launchCount = iter->second;
   if (--launchCount == 0)
      s_pendingUserLaunchCount.erase(iter);
}

void addPendingUserLaunch(const std::string& username)
{
   auto iter = s_pendingUserLaunchCount.find(username);
   if (iter == s_pendingUserLaunchCount.end())
   {
      s_pendingUserLaunchCount.insert({username, 1});
   }
   else
   {
      int32_t& launchCount = iter->second;
      ++launchCount;
   }
}

void removePendingLaunch(const std::string& username)
{
   int maxUsers = core::activation::users();
   int maxSessions = core::activation::sessions();

   if (maxUsers > 0 || maxSessions > 0)
   {
      LOCK_MUTEX(s_licenseMutex)
      {
         if (maxUsers > 0)
         {
            removePendingUserLaunch(username);
         }

         if (maxSessions > 0)
         {
            // ensure that pending launch count cannot go below 0
            // this should not be possible but we guard here for extra precaution
            if (s_pendingLaunchCount > 0)
               --s_pendingLaunchCount;
         }
      }
      END_LOCK_MUTEX
   }
}

void handleJobLauncherLaunchResponse(bool licenseLimitedSession,
                                     const std::string& username,
                                     const http::ResponseHandler& handler,
                                     const http::Response& response)
{
   if (licenseLimitedSession)
      removePendingLaunch(username);

   handler(response);
}

void handleLaunchResponse(bool licenseLimitedSession,
                          const std::string& username,
                          const http::Response& response)
{
   if (licenseLimitedSession)
      removePendingLaunch(username);
}

void handleJobLauncherLaunchError(bool licenseLimitedSession,
                                  const std::string& username,
                                  const http::ErrorHandler& handler,
                                  const Error& error)
{
   if (licenseLimitedSession)
      removePendingLaunch(username);

   handler(error);
}

void handleLaunchError(bool licenseLimitedSession,
                       const std::string& username,
                       const Error& error)
{
   if (!http::isConnectionTerminatedError(error))
      LOG_ERROR(error);

   if (licenseLimitedSession)
      removePendingLaunch(username);
}

Error addCredentials(r_util::SessionLaunchProfile* pProfile)
{
   if (passwordManager().isActive())
   {
      if (useJobLauncher() && !launcherSsl())
      {
         // if we are launching sessions through the job launcher, we can only safely forward
         // the user's password over an SSL connection, otherwise it could be sniffed
         // if SSL is not enabled, do not forward the password
         return Success();
      }

      // do we have a password?
      const char * pw = passwordManager().get(pProfile->context.username);
      if (pw == NULL)
         return Error(errc::AuthenticationError, ERROR_LOCATION);

      // it is still valid?
      if (!pam_auth::pamLogin(pProfile->context.username, pw))
         return Error(errc::AuthenticationError, ERROR_LOCATION);

      // okay, add it to the profile
      pProfile->password = std::string(pw);
   }

   return Success();
}

core::Error writeSessionLaunchProfile(const r_util::SessionLaunchProfile& profile,
                                      std::string* pStr)
{
   // make a copy of the profile so we can modify it
   r_util::SessionLaunchProfile launchProfile = profile;

   // add credentials if necessary
   Error error = addCredentials(&launchProfile);
   if (error)
      return error;

   // write the profile as json
   using namespace r_util;
   json::Object profileJson = sessionLaunchProfileToJson(launchProfile);
   std::ostringstream ostr;
   json::write(profileJson, ostr);

   *pStr = ostr.str();
   return Success();
}

std::vector<std::string> getLauncherArgs()
{
   std::vector<std::string> args;
   args.push_back("--server-user");
   args.push_back(server::options().serverUser());
   args.push_back("--" kServerProjectSharing);
   args.push_back(server::getServerStringOption(kServerProjectSharing));
   args.push_back("--" kSharedStoragePath);
   args.push_back(server::options().getOverlayOption(kSharedStoragePath));

   if (usePamSessions())
   {
      args.push_back("--pam-sessions-enabled");
      args.push_back("1");

      args.push_back("--pam-profile");
      args.push_back(server::getServerStringOption(kAuthPamSessionsProfile));
      args.push_back("--pam-sessions-close");
      args.push_back(server::getServerStringOption(kAuthPamSessionsClose));
      args.push_back("--pam-sessions-require-password-prompt");
      args.push_back(server::options().authPamRequirePasswordPrompt() ? "1" : "0");
   }
   else
   {
      args.push_back("--pam-sessions-enabled");
      args.push_back("0");
   }

   return args;
}

Error jobLauncherSessionLaunch(boost::asio::io_service& ioService,
                               const r_util::SessionLaunchProfile& profile,
                               const http::Request& request,
                               bool licenseLimitedSession,
                               const http::ResponseHandler& onLaunch,
                               const http::ErrorHandler& onError)
{
   // add credentials (if possible) to the launch profile
   r_util::SessionLaunchProfile launchProfile = profile;

   Error error = addCredentials(&launchProfile);
   if (error)
      return error;

   http::ResponseHandler launchFunc;
   if (onLaunch)
      launchFunc = boost::bind(handleJobLauncherLaunchResponse, licenseLimitedSession, profile.context.username, onLaunch, _1);
   else
      launchFunc = boost::bind(handleLaunchResponse, licenseLimitedSession, profile.context.username, _1);

   http::ErrorHandler errorFunc;
   if (onError)
      errorFunc = boost::bind(handleJobLauncherLaunchError, licenseLimitedSession, profile.context.username, onError, _1);
   else
      errorFunc = boost::bind(handleLaunchError, licenseLimitedSession, profile.context.username, _1);

   error = job_launcher::launchSession(launchProfile,
                                       getJobLauncherArgs(),
                                       request,
                                       launchFunc,
                                       errorFunc);

   if (error)
   {
      handleLaunchError(licenseLimitedSession, profile.context.username, error);
      return error;
   }

   return Success();
}

Error checkSessionLimit(const std::vector<server_core::sessions::SessionInfo>& activeSessions,
                        const std::string& username,
                        bool* pSoftUserLimitReached)
{
   int maxUsers = core::activation::users();
   int maxSessions = core::activation::sessions();

   LOCK_MUTEX(s_licenseMutex)
   {
      bool addPendingLaunch = false;

      if (maxSessions > 0)
      {
         int numSessions = activeSessions.size();

         if (numSessions > maxSessions - s_pendingLaunchCount - 1)
         {
            // maximum amount of sessions has been hit
            Error error = systemError(boost::system::errc::operation_not_permitted,
                                      "The maximum amount of concurrent sessions (" +
                                         safe_convert::numberToString(maxSessions) + ") "
                                         "for this license has been reached",
                                      ERROR_LOCATION);
            error.addProperty("licenseError", "sessions");
            return error;
         }

         addPendingLaunch = true;
      }

      if (maxUsers > 0)
      {
         // get list of unique users running a session
         std::set<std::string> uniqueUsers;
         for (const server_core::sessions::SessionInfo& session : activeSessions)
         {
            uniqueUsers.insert(session.username);
         }

         // check to see if the user is already running a session
         bool userIsRunningASession = uniqueUsers.count(username) == 1;

         // combine the pending user launches with the already running sessions
         for (const auto& pair : s_pendingUserLaunchCount)
         {
            uniqueUsers.insert(pair.first);
         }

         // check to see if the amount of total concurrent users has been hit
         // we need to subtract out this user from the total if he is not already
         // running or launching a session, since his session successfully launching should count against the total
         int thisUserCountModifier = uniqueUsers.count(username) == 1 ? 0 : 1;
         int uniqueUserCount = static_cast<int>(uniqueUsers.size());

         // we consider the "soft" limit to be reached when the number of provisioned users
         // in the license has been reached
         //
         // we consider the "hard" limit to be reached when the number of provisioned users
         // x2 has been reached
         //
         // if the soft limit is hit, the user will see a license warning in their IDE
         bool hardLimitReached = (uniqueUserCount > (maxUsers * 2) - thisUserCountModifier);
         bool softLimitReached = (uniqueUserCount > maxUsers - thisUserCountModifier);
         *pSoftUserLimitReached = softLimitReached;

         // user already has a running session, so he can start another one
         // regardless of whether or not the concurrent limit has been reached
         // we do this check here after checking to see if the soft limit has been reached
         // because we still want the warning to show up in sessions if over capacity of the license
         if (userIsRunningASession)
         {
            if (addPendingLaunch)
               ++s_pendingLaunchCount;

            addPendingUserLaunch(username);
            return Success();
         }

         if (hardLimitReached)
         {
            // maximum amount of users has been hit
            Error error = systemError(boost::system::errc::operation_not_permitted,
                                      "The maximum amount of unique concurrent users (" +
                                         safe_convert::numberToString(maxUsers) + ") "
                                         "for this license has been reached",
                                      ERROR_LOCATION);
            error.addProperty("licenseError", "users");
            return error;
         }

         // add this launching user to the set of pending unique users
         // that is, unique users who have started a session launch but have not completed yet
         addPendingUserLaunch(username);
      }

      if (addPendingLaunch)
         ++s_pendingLaunchCount;
   }
   END_LOCK_MUTEX

   return Success();
}

void getLauncherSessions(boost::function<void(std::vector<server_core::sessions::SessionInfo>)> onComplete,
                         const http::ErrorHandler& onError)
{
   server::job_launcher::getLauncherSessions("*", {"user"}, {"Pending", "Running"},
    [=](const json::Array& jobs)
    {
       // each entry is  an active session (pending or running state)
       std::vector<server_core::sessions::SessionInfo> sessionInfos;
       for (json::Array::iterator it = jobs.begin(); it != jobs.end(); ++it)
       {
          const json::Object& jobObj = (*it).get_obj();

          server_core::sessions::SessionInfo info;

          Error error = json::readObject(jobObj, "user", &info.username);
          if (error)
          {
             onError(error);
             return;
          }

          sessionInfos.push_back(info);
       }

       onComplete(sessionInfos);
    }, onError);
}

void getSessions(boost::function<void(std::vector<server_core::sessions::SessionInfo>)> onComplete,
                 const http::ErrorHandler& onError)
{
   if (useJobLauncher())
   {
      return getLauncherSessions(onComplete, onError);
   }
   else
   {
      std::vector<server_core::sessions::SessionInfo> activeSessions;
      Error error = server_core::sessions::getActiveSessions(&activeSessions);
      if (error)
      {
         onError(error);
         return;
      }

      onComplete(activeSessions);
   }
}

void getLauncherSessionLimit(const std::string& username,
                             boost::function<void(bool, bool)> onComplete,
                             const http::ErrorHandler& onError)
{
   int maxUsers = core::activation::users();
   int maxSessions = core::activation::sessions();

   if (maxUsers <= 0 && maxSessions <= 0)
   {
      // we're done - there is no license limit in place
      onComplete(false, false);
      return;
   }

   getLauncherSessions(
    [=](const std::vector<server_core::sessions::SessionInfo>& sessionInfos)
    {
       bool softLimitReached = false;
       Error error = checkSessionLimit(sessionInfos, username, &softLimitReached);
       if (error)
       {
          LOG_ERROR(error);
          onError(error);
          return;
       }

       // done - there is a license limit in place, but this session is allowed to launch
       onComplete(true, softLimitReached);
    }, onError);
}

Error getSessionLimit(const std::string& username,
                      bool* pLicenseLimitedSession,
                      bool* pSoftLimitReached)
{
   *pLicenseLimitedSession = false;

   int maxUsers = core::activation::users();
   int maxSessions = core::activation::sessions();

   if (maxUsers > 0 || maxSessions > 0)
   {
      *pLicenseLimitedSession = true;

      std::vector<server_core::sessions::SessionInfo> activeSessions;

      Error error = server_core::sessions::getActiveSessions(&activeSessions);
      if (error)
         return error;

      error = checkSessionLimit(activeSessions, username, pSoftLimitReached);
      if (error)
         return error;
   }

   return Success();
}

void getUserLicensingLimits(boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   getSessions(
    [=](const std::vector<server_core::sessions::SessionInfo>& sessions)
    {
       int maxUsers = core::activation::users();
       int maxSessions = core::activation::sessions();

       json::Object limits;
       limits["maxUsers"] = maxUsers;
       limits["maxSessions"] = maxSessions;
       limits["currentSessions"] = sessions.size();

       std::set<std::string> uniqueUsers;
       for (const server_core::sessions::SessionInfo& session : sessions)
       {
          uniqueUsers.insert(session.username);
       }

       limits["currentUsers"] = uniqueUsers.size();

       json::JsonRpcResponse response;
       response.setResult(limits);

       json::setJsonRpcResponse(response, &(pConnection->response()));
       pConnection->writeResponse();
    },
    [=](const Error& error)
    {
       json::JsonRpcResponse response;
       response.setError(error);

       json::setJsonRpcResponse(response, &(pConnection->response()));
       pConnection->writeResponse();
    });
}

void applyLicenseWarning(r_util::SessionLaunchProfile& profile)
{
   profile.config.environment.push_back({kRStudioSessionUserLicenseSoftLimitReached, "1"});
}

Error enqueueSessionLaunch(
      boost::shared_ptr<secure_dictionary::SecureDictionary> ptrSecrets,
      UidType serverUserUid,
      boost::asio::io_service& ioService,
      const r_util::SessionLaunchProfile& profile,
      const http::Request& request,
      const http::ResponseHandler& onLaunch,
      const http::ErrorHandler& onError)
{
   r_util::SessionLaunchProfile modifiedProfile = profile;

   // short circuit - if we are in Job Launcher mode and this is a request to launch an actual session
   // use the jobLauncherSessionLaunch function to route this request through the Job Launcher
   if (useJobLauncher() && profile.executablePath.find("rsession") != std::string::npos)
   {
      boost::shared_ptr<http::Request> pRequest = boost::make_shared<http::Request>();
      pRequest->assign(request);

      getLauncherSessionLimit(profile.context.username,
       [&ioService, modifiedProfile, pRequest, onLaunch, onError]
       (bool licenseLimitedSession, bool softLimitReached) mutable
       {
          if (softLimitReached)
             applyLicenseWarning(modifiedProfile);

          Error error = jobLauncherSessionLaunch(ioService, modifiedProfile, *pRequest,
                                                 licenseLimitedSession, onLaunch, onError);
          if (error)
             onError(error);

       }, onError);

      // all asynchronous errors propogated through http error handler
      return Success();
   }

   // check to make sure the concurrent user/sessions count has not been exceeded
   // we only check this if we are launching an actual session process - other user
   // processes (like workspaces) do not count against the limit
   bool licenseLimitedSession = false;
   if (profile.executablePath.find("rsession") != std::string::npos)
   {
      bool softLimitReached = false;
      Error error = getSessionLimit(profile.context.username, &licenseLimitedSession, &softLimitReached);
      if (error)
         return error;

      if (softLimitReached)
         applyLicenseWarning(modifiedProfile);
   }

   // local session mode (no job launcher)
   // use the traditional launching mechanism
   std::string profileStr;
   Error error = writeSessionLaunchProfile(modifiedProfile, &profileStr);
   if (error)
   {
      // failed to write profile, but the user was marked as pending launch
      // so it needs to be cleared
      if (licenseLimitedSession)
         removePendingLaunch(profile.context.username);

      return error;
   }

   // emit launch request
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ioService, 
         launcherSocketPath(),
         false, // log to stderr
         serverUserUid));
   http::Request& req = pClient->request();
   req.setMethod("POST"); 
   req.setUri(kLaunchEndpoint);
   req.setBody(profileStr);
   req.addHeader(http::Header(kLauncherSharedSecretHeader, 
            ptrSecrets->get(kLauncherSharedSecretEnvVar)));
   pClient->execute(onLaunch ? onLaunch :
                               boost::bind(handleLaunchResponse, licenseLimitedSession, profile.context.username, _1),
                    onError ? onError :
                              boost::bind(handleLaunchError, licenseLimitedSession, profile.context.username, _1));

   return Success();
}

} // anonymous namespace

std::vector<std::string> getJobLauncherArgs()
{
   std::vector<std::string> args = getLauncherArgs();

   // job launcher mode uses rserver-launcher in "stdin" mode
   // this causes the executable to receive its command from stdin instead of reading from a socket
   // this is done so that rserver-launcher can set up the session executable
   // on the host picked by the job launcher
   args.push_back("--" kLauncherStdinMode);

   return args;
}

Error initialize()
{
   // generate a unique secret for the launcher
   boost::shared_ptr<secure_dictionary::SecureDictionary> ptrSecrets =
      boost::make_shared<secure_dictionary::SecureDictionary>();
   ptrSecrets->allocate();
   ptrSecrets->set(kLauncherSharedSecretEnvVar,
                   core::system::generateUuid());

   // look up the user ID for the server user (we expect the socket to be
   // owned by this user)
   core::system::user::User serverUser;
   Error error = core::system::user::userFromUsername(
         options().serverUser(), &serverUser);
   if (error)
      return error;

   // install a custom handler for session launching
   sessionManager().setSessionLaunchFunction(
            boost::bind(enqueueSessionLaunch, ptrSecrets, serverUser.userId, _1, _2, _3, _4, _5));

   std::vector<std::string> args = getLauncherArgs();

   // environment
   core::system::Options environment;
   environment.push_back(std::make_pair(
                              kMonitorSharedSecretEnvVar,
                              server::options().monitorSharedSecret()));
   environment.push_back(std::make_pair(
                              kLauncherSharedSecretEnvVar,
                              ptrSecrets->get(kLauncherSharedSecretEnvVar)));
   environment.push_back(std::make_pair(
                              kRStudioMinimumUserId,
                              safe_convert::numberToString(server::options().authMinimumUserId())));
   environment.push_back(std::make_pair(
                              kLauncherSocketPathEnvVar,
                              launcherSocketPath().absolutePath()));
   if (getServerBoolOption(kServerRVersionsMultiple))
   {
      environment.push_back(std::make_pair(
                              kRStudioRVersionsPath,
                              server::getServerPathOption(kRVersionsPath)
                                                          .absolutePath()));
   }

   if (!usePamSessions())
   {
      // if we are not using PAM sessions, we need to copy over the PATH variable
      // this is important for sessions, where things like the terminal depend on some sort
      // of path to find bash
      //
      // normally this would be picked up when logging into PAM, but since PAM won't be used
      // we will take the PATH of this currently running process as a fallback
      // this is the same mechanism that used to be used in ServerSessionManager::launchAndTrackSession
      environment.push_back(std::make_pair("PATH", core::system::getenv("PATH")));
   }

   // register the launcher executable with the process monitor
   processMonitor().registerProcess(
     getServerPathOption(kLauncherPath),
     args,
     environment,
     true);

   // uri handler for getting latest license limits - we cannot simply
   // pass the values to external applications on start because they can change
   // for example, if a licensing server is used the license state may not yet
   // even be initialized
   session_rpc::addHandler("/user-licensing-limits",
                           boost::bind(getUserLicensingLimits, _2));

   return Success();
}

} // namespace launcher
} // namespace server
} // namespace rstudio

