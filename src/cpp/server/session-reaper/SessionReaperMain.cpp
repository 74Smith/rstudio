/*
 * SessionReaperMain.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include <sys/capability.h>
#include <sys/types.h>
#include <signal.h>
#include <stdio.h>

#include <boost/algorithm/string.hpp>
#include <boost/bind/bind.hpp>
#include <boost/foreach.hpp>
#include <boost/thread/thread.hpp>

#include <shared_core/Error.hpp>

#include <core/FileLock.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>
#include <core/SocketRpc.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/Xdg.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/r_util/RUserData.hpp>

#include <server/ServerConstants.hpp>

#include <server_core/SecureKeyFile.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include <session/SessionScopes.hpp>

#include "SessionReaperOptions.hpp"

using namespace rstudio;
using namespace core;
using namespace server_core;
using namespace session_reaper;
using namespace r_util;
using namespace boost::posix_time;

const char * const kProgramIdentity = "rserver-session-reaper";

Error dropCaps()
{
   // CAP_KILL-- allows us to kill processes
   // used to kill stale sessions
   //
   // CAP_DAC_OVERRIDE -- allows us to read/dete arbitrary files/dirs
   // this is used for cleaning up global sessions data
   //
   cap_value_t needed[] = { CAP_DAC_OVERRIDE, CAP_KILL };
   const int numCaps = sizeof(needed) / sizeof(needed[0]);
   cap_t caps;

   // get the initial set of capabilities
   caps = ::cap_get_proc();
   if (caps == NULL)
      return systemError(errno, ERROR_LOCATION);

   // check to see that we are permitted to acquire each of these
   // capabilities. if we aren't (e.g. server not running as root) don't try
   for (int i = 0; i < numCaps; i++)
   {
      cap_flag_value_t val;
      if (::cap_get_flag(caps, needed[i], CAP_PERMITTED, &val))
         return systemError(errno, ERROR_LOCATION);
      if (val != CAP_SET)
         return Success();
   }

   // clear the capability set to remove all capabilities we don't need
   if (::cap_clear(caps))
      return systemError(errno, ERROR_LOCATION);

   // set up the capability we need
   if (::cap_set_flag(caps, CAP_EFFECTIVE, numCaps, needed, CAP_SET))
      return systemError(errno, ERROR_LOCATION);
   if (::cap_set_flag(caps, CAP_PERMITTED, numCaps, needed, CAP_SET))
      return systemError(errno, ERROR_LOCATION);

   // apply the new set of capabilities
   if (::cap_set_proc(caps))
      return systemError(errno, ERROR_LOCATION);

   return Success();
}

bool waitForProcessToExit(pid_t pid)
{
   int elapsedTries = 0;

   do
   {
      if (!system::isProcessRunning(pid))
      {
         return true;
      }

      boost::this_thread::sleep(boost::posix_time::milliseconds(100));
   } while (++elapsedTries < 150);

   return false;
}

bool killLauncherSession(const boost::shared_ptr<GlobalActiveSession>& pSession)
{
   // build kill rpc request
   json::Array params;
   params.push_back(json::Value(pSession->sessionId()));
   params.push_back(json::Value(pSession->username()));

   core::json::Object rpcJson;
   rpcJson["method"] = "kill_session";
   rpcJson["params"] = params;

   // send rpc request
   json::Value result;
   // Using the internal session-rpc server and the session-rpc-key secret
   FilePath localSocket(core::system::getenv(kServerRpcSocketPathEnvVar));

   Error error = socket_rpc::invokeRpc(localSocket,
                                       "/job_launcher_rpc/kill_session",
                                       rpcJson,
                                       &result);

   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   // parse result
   if (!result.isObject())
   {
      LOG_WARNING_MESSAGE("Received invalid RPC response: " + result.write());
      return false;
   }

   bool success;
   error = json::readObject(result.getObject(), json::kRpcResult, success);
   if (error || !success)
      return false;

   return true;
}

bool killLocalSession(const boost::shared_ptr<GlobalActiveSession>& pSession)
{
   using namespace server_core::sessions;

   // check to see if the session is still running
   // by checking the .pid file that matches the session id (muti-session)
   // or checking the single-session pid file
   pid_t pid = options().multiSession() ? findSessionPid(pSession->sessionId(), pSession->username()) :
                                          readSingleSessionPid(pSession->username());

   // if the session is still running, kill it
   if (pid > 0 && system::isProcessRunning(pid))
   {
      // kill the process's children first
      Error error = system::terminateChildProcesses(pid, SIGKILL);
      if (error)
         LOG_ERROR(error);

      if (::kill(pid, SIGTERM) == -1)
      {
         LOG_ERROR(systemError(errno, ERROR_LOCATION));
      }

      // wait for the session to finish gracefully coming down
      // if it does not, forcefully kill it
      if (!waitForProcessToExit(pid))
      {
         if (::kill(pid, SIGKILL) == -1)
         {
            LOG_ERROR(systemError(errno, ERROR_LOCATION));
         }
      }

      // killed the session
      return true;
   }

   // did not kill the session
   return false;
}

bool killSession(const boost::shared_ptr<GlobalActiveSession>& session)
{
   if (options().launcherSessions())
      return killLauncherSession(session);

   return killLocalSession(session);
}

int main(int argc, char * const argv[])
{
   try
   {
      // initialize log
      core::log::setProgramId(kProgramIdentity);
      core::system::initializeLog(kProgramIdentity, core::log::LogLevel::WARN);

      // restore root privilege
      Error error = core::system::restoreRoot();
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      // lower our capabilities to just those that we need
      error = dropCaps();
      if (error)
      {
          LOG_ERROR(error);
          return EXIT_FAILURE;
      }

      // ignore SIGPIPE
      error = core::system::ignoreSignal(core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // must have priv to run
      if (!core::system::realUserIsRoot())
      {
         LOG_ERROR_MESSAGE("Must run rserver-session-reaper as root");
         return EXIT_FAILURE;
      }

      std::string secret;
      error = key_file::readSecureKeyFile("session-rpc-key", &secret);
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      error = socket_rpc::initializeSecret(secret);
      if (error)
      {
         LOG_ERROR(error);
         return EXIT_FAILURE;
      }

      // read options
      Options& options = session_reaper::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode();

      FileLock::initialize();

      FilePath globalSessionsDir = FilePath(options.globalSessionsDir());
      if (!globalSessionsDir.exists())
         return EXIT_SUCCESS;

      std::vector<FilePath> userDirs;
      globalSessionsDir.getChildren(userDirs);

      BOOST_FOREACH(const FilePath& activeSessionsDir, userDirs)
      {
         if (!activeSessionsDir.isDirectory()) continue;

         std::vector<boost::shared_ptr<GlobalActiveSession> > sessions =
               GlobalActiveSessions(activeSessionsDir).list();

         BOOST_FOREACH(const boost::shared_ptr<GlobalActiveSession>& session, sessions)
         {
            std::string userHomeDir = session->userHomeDir();
            std::string sessionId = session->sessionId();
            std::string username = session->username();
            double sessionTimeoutKillHours = session->sessionTimeoutKillHours();

            // if the session timeout kill feature is disabled, do nothing
            if (sessionTimeoutKillHours == 0)
               continue;

            // if any important data was not present in the session file
            // we will not attempt to do anything
            if (userHomeDir.empty() || sessionId.empty() || username.empty())
               continue;

            // compute scratch path for this user
            FilePath scratchPath = core::system::xdg::userDataDir(username,
                  FilePath(userHomeDir));

            // If we can't get the user information, we won't be able to create the active sessions object, 
            // so quit early.
            system::User user;
            Error error = system::User::getUserFromIdentifier(username, user);
            if (error)
            {
               LOG_ERROR(error);
               continue;
            }

            std::shared_ptr<r_util::IActiveSessionsStorage> storage;
            if (options.sessionUseFileStorage())
            {
               // if the storage path does not exist, we won't be able to read any metadata, so bail
               // out now. note also that ActiveSessions (below) ensures that the scratch path exists,
               // and we don't want create the directories here because they'll have the wrong
               // ownership and permissions.
               if (!ActiveSessions::storagePath(scratchPath).exists())
               {
                  LOG_DEBUG_MESSAGE("Not stopping sessions - unable to access session storage path: " + scratchPath.getAbsolutePath());
                  continue;
               }
               storage.reset(new r_util::FileActiveSessionsStorage(scratchPath, rstudio::session::filePathToProjectId(scratchPath, FilePath(options.sharedStoragePath()))));
            }
            else
               storage.reset(new r_util::RpcActiveSessionsStorage(user, scratchPath, r_util::RpcActiveSessionsStorage::getDefaultRpcFunc()));

            // load the active session metadata
            ActiveSessions activeSessions(storage, scratchPath);
            boost::shared_ptr<ActiveSession> activeSession = activeSessions.get(sessionId);

            // it's possible we do not have permission to read the user directories
            // (for example, if the mount is root squashed) - if this is the case,
            // do not attempt to kill any sessions as we cannot accurately determine
            // when the session was last used
            if (activeSession->empty())
            {
               LOG_DEBUG_MESSAGE("No active session: " + sessionId);
               continue;
            }

            // check the session's last update time
            int64_t lastUsedMillis = (int64_t) activeSession->lastUsed();
            if (lastUsedMillis == 0)
            {
               LOG_DEBUG_MESSAGE("Skipping session with no last used timestamp: " + sessionId);
               continue;
            }

            // convert the last used millis since epoch into posix time
            ptime lastUsedTime = date_time::timeFromMillisecondsSinceEpoch(lastUsedMillis);
            // convert hours to seconds to support fractional hour values
            long killTimeoutSeconds = static_cast<long>(sessionTimeoutKillHours * 3600);
            ptime killTime = lastUsedTime + seconds(killTimeoutSeconds);
            ptime now = microsec_clock::universal_time();

            // do nothing to the session if it's not yet time
            if (killTime > now)
            {
               LOG_DEBUG_MESSAGE("Monitoring: " + username + ":" + sessionId + " with " + std::to_string((killTime - now).total_seconds()) + " secs remaining");
               continue;
            }
            else
               LOG_DEBUG_MESSAGE("Terminating session: " + session->username() + ":" + session->sessionId() + ": with " +
                                 std::to_string((now - killTime).total_seconds()) + " seconds over session-timeout-kill-hours");

            // only clean up the session directory if the session is killed
            bool performCleanup = killSession(session);

            if (!performCleanup)
            {
               // if we should have cleaned up the session by now
               // but it is some time quite far past when it should have been cleaned up
               // then the cleaning up of the session process + data was unable to be performed
               // by the responsbile node, such as if the rserver process was shut down
               // in this case we will just go ahead and clean up the data ourselves
               ptime forceCleanupTime = killTime + hours(1);
               if (now > forceCleanupTime)
                  performCleanup = true;
            }

            if (performCleanup && options.sessionUseFileStorage())
            {
               // acquire a lock to ensure that only one reaper process in an entire cluster reaps
               // a specific session
               boost::shared_ptr<FileLock> lock = FileLock::createDefault();
               std::string lockName = std::string("session-reaper-") + activeSession->id() + ".lock";
               ScopedFileLock fileLock(lock, globalSessionsDir.completeChildPath(lockName));
               error = fileLock.error();
               if (error)
               {
                  // if we could not acquire the lock, some other reaper has.
                  // simply do nothing, as the other reaper will do the cleanup
                  continue;
               }

               // delete the session data, but only if we are not in single session mode
               // otherwise, deleting it would clean out project settings as well, which we want
               // to maintain
               if (options.multiSession())
               {
                  Error error = activeSession->destroy();
                  if (error)
                  {
                     LOG_ERROR(error);
                  }
               }
               else
               {
                  // for single session mode, we just want to ensure that we set the abend flag to false
                  // since the session was purposely, forcefully stopped and did not crash
                  Settings sessionSettings;
                  FilePath settingsPath = activeSession->scratchPath().completeChildPath("session-persistent-state");
                  Error error = sessionSettings.initialize(settingsPath);
                  if (error)
                  {
                     LOG_ERROR(error);
                  }
                  else
                  {
                     sessionSettings.set("abend", false);
                  }
               }

               error = session->destroy();
               if (error)
               {
                  LOG_ERROR(error);
               }
            }
         }
      }

      FileLock::cleanUp();
      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION

   // if we got this far we had an unexpected exception
   FileLock::cleanUp();
   return EXIT_FAILURE;
}

