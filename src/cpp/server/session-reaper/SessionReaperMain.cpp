/*
 * SessionReaperMain.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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
#include <boost/bind.hpp>
#include <boost/foreach.hpp>
#include <boost/thread/thread.hpp>

#include <core/Error.hpp>
#include <core/FileLock.hpp>
#include <core/FileSerializer.hpp>
#include <core/Log.hpp>
#include <core/ProgramStatus.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/r_util/RUserData.hpp>

#include "SessionReaperOptions.hpp"

using namespace rstudio;
using namespace core;
using namespace session_reaper;
using namespace r_util;
using namespace boost::posix_time;

const char * const kProgramIdentity = "rserver-session-reaper";

#define kSessionTmpDir     "/tmp/rstudio-rsession"

bool findPidFile(int level,
                 const FilePath& file,
                 const std::string& fileToFind,
                 boost::shared_ptr<FilePath> *pPath)
{
   if (file.filename() == fileToFind)
   {
      (*pPath).reset(new FilePath(file.absolutePath()));
      return false;
   }

   return true;
}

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

std::string readPid(const core::FilePath& pidFilePath)
{
   using namespace rstudio::core;

   std::string pid;
   Error error = core::readStringFromFile(pidFilePath, &pid);
   if (error)
      LOG_ERROR(error);

   return boost::algorithm::trim_copy(pid);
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

int main(int argc, char * const argv[])
{
   try
   {
      // initialize log
      initializeSystemLog(kProgramIdentity, core::system::kLogLevelWarning);

      // lower our capabilities to just those that we need
      Error error = dropCaps();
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

      // read options
      Options& options = session_reaper::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode() ;

      FileLock::initialize();

      FilePath globalSessionsDir = FilePath(options.globalSessionsDir());
      if (!globalSessionsDir.exists())
         return EXIT_SUCCESS;

      std::vector<FilePath> userDirs;
      globalSessionsDir.children(&userDirs);

      BOOST_FOREACH(const FilePath& activeSessionsDir, userDirs)
      {
         if (!activeSessionsDir.isDirectory()) continue;

         std::vector<boost::shared_ptr<GlobalActiveSession> > sessions =
               GlobalActiveSessions(activeSessionsDir).list();

         BOOST_FOREACH(const boost::shared_ptr<GlobalActiveSession> session, sessions)
         {
            std::string userHomeDir = session->userHomeDir();
            std::string sessionId = session->sessionId();
            std::string username = session->username();
            int sessionTimeoutKillHours = session->sessionTimeoutKillHours();

            // if the session timeout kill feature is disabled, do nothing
            if (sessionTimeoutKillHours == 0)
               continue;

            // if any important data was not present in the session file
            // we will not attempt to do anything
            if (userHomeDir.empty() || sessionId.empty() || username.empty())
               continue;

            UserDirectories userDirs = userDirectories(SessionTypeServer, userHomeDir);

            // load the active session metadata
            ActiveSessions activeSessions(FilePath(userDirs.scratchPath));
            boost::shared_ptr<ActiveSession> activeSession = activeSessions.get(sessionId);

            // check the session's last update time
            double lastUsedMillis = activeSession->lastUsed();

            // convert the last used millis since epoch into posix time
            ptime lastUsedTime = date_time::timeFromMillisecondsSinceEpoch((int64_t)lastUsedMillis);
            ptime killTime = lastUsedTime + hours(sessionTimeoutKillHours);
            ptime now = microsec_clock::universal_time();

            // only perform cleanup if we are able to find the pid file that corresponds
            // to the session. that will be the case if this session is owned by the currently
            // executing node in the cluster. if we don't find it, do nothing so the owning
            // node can perform the cleanup
            bool performCleanup = true;

            if (killTime <= now)
            {
               // check to see if the session is still running
               // by finding the .pid file that matches the session id
               FilePath pidDir(std::string(kSessionTmpDir) + "/" + username + "-ds");
               if (pidDir.exists())
               {
                  boost::shared_ptr<FilePath> filePath;
                  pidDir.childrenRecursive(boost::bind(findPidFile,
                                                       _1,
                                                       _2,
                                                       activeSession->id() + ".pid",
                                                       &filePath));

                  if (filePath)
                  {
                     std::string pidStr = readPid(*filePath);
                     pid_t pid = safe_convert::stringTo<pid_t>(pidStr, 0);

                     // if the session is still running, kill it
                     if (pid != 0)
                     {
                        if (system::isProcessRunning(pid))
                        {
                           if (::kill(pid, SIGTERM) == -1)
                           {
                              LOG_ERROR(systemError(errno, ERROR_LOCATION));
                           }

                           // wait for the process to finish gracefully coming down
                           // if it does not, forcefully kill it
                           if (!waitForProcessToExit(pid))
                           {
                              if (::kill(pid, SIGKILL) == -1)
                              {
                                 LOG_ERROR(systemError(errno, ERROR_LOCATION));
                              }
                           }

                           // kill the process's children
                           Error error = system::terminateChildProcesses(pid);
                           if (error)
                              LOG_ERROR(error);
                        }
                     }
                  }
                  else
                     performCleanup = false;
               }
               else
                  performCleanup = false;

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

               if (performCleanup)
               {
                  // acquire a lock to ensure that only one reaper process in an entire cluster reaps
                  // a specific session
                  boost::shared_ptr<FileLock> lock = FileLock::createDefault();
                  std::string lockName = std::string("session-reaper-") + activeSession->id() + ".lock";
                  ScopedFileLock fileLock(lock, globalSessionsDir.childPath(lockName));
                  error = fileLock.error();
                  if (error)
                  {
                     // if we could not acquire the lock, some other reaper has.
                     // simply do nothing, as the other reaper will do the cleanup
                     continue;
                  }

                  // delete the session data
                  Error error = activeSession->destroy();
                  if (error)
                  {
                     LOG_ERROR(error);
                  }

                  error = session->destroy();
                  if (error)
                  {
                     LOG_ERROR(error);
                  }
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
   return EXIT_FAILURE ;
}

