/*
 * ServerMainOverlay.cpp
 *
 * Copyright (C) 2009-16 by RStudio, Inc.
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

#include <boost/bind.hpp>

#include <core/Error.hpp>
#include <core/Exec.hpp>
#include <core/system/FileMode.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/r_util/RActiveSessions.hpp>
#include <core/r_util/RSessionLaunchProfile.hpp>
#include <core/r_util/RUserData.hpp>
#include <server_core/SecureKeyFile.hpp>
#include <server_core/SocketRpc.hpp>

#include <server/ServerProcessMonitor.hpp>
#include <server/ServerProcessSupervisor.hpp>
#include <server/ServerScheduler.hpp>

#include <server/ServerPasswordManager.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <session/SessionScopes.hpp>

#include "ServerActivation.hpp"
#include "ServerAdmin.hpp"
#include "ServerDistributedEvents.hpp"
#include "ServerNginx.hpp"
#include "ServerSessionLauncher.hpp"
#include "ServerMonitor.hpp"
#include "ServerHealthCheck.hpp"
#include "ServerProxyAuth.hpp"
#include "ServerSessionExec.hpp"
#include "ServerSharedStorage.hpp"
#include "ServerUserProfiles.hpp"
#include "ServerMultiSession.hpp"
#include "ServerRVersions.hpp"
#include "ServerAcls.hpp"
#include "ServerSessionRpc.hpp"
#include "ServerJobLauncher.hpp"
#include "load_balancer/LoadBalancer.hpp"
#include "workspaces/Workspaces.hpp"

#include "google_auth/ServerGoogleOAuth.hpp"

#define kServerTmpDir      "/tmp/rstudio-rserver"

using namespace rstudio::core ;

namespace rstudio {
namespace server {
namespace overlay {

namespace {

std::string s_rpcSecret;

bool obtainRootPriv()
{
   Error error = system::restorePriv();
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return true;
}

void dropRootPriv()
{
   // drop root priv if we are not supposed to run as root
   std::string runAsUser = options().serverUser();
   if (!runAsUser.empty())
   {
      Error error = core::system::temporarilyDropPriv(runAsUser);
      if (error)
         LOG_ERROR(error);
   }
}

FilePath getGlobalSessionsDir()
{
   std::string rootDir = options().getOverlayOption(kSessionSharedStoragePath);
   if (rootDir.empty())
      rootDir = kServerTmpDir;

   FilePath activeSessionsDir = FilePath(rootDir).childPath("sessions");
   return activeSessionsDir;
}

bool launcherSessionsEnabled()
{
   return getServerBoolOption(kLauncherSessionsEnabled) &&
          activation::launcherEnabled();
}

bool deleteStaleSessions()
{
   using namespace r_util;
   using namespace boost::posix_time;

   FilePath activeSessionsDir = getGlobalSessionsDir();
   if (!activeSessionsDir.exists())
      return true;

   // spawn the reaper process which will clean up
   // stale sessions
   std::string reaperProgram = options().getOverlayOption(kServerSessionReaperPath);
   if (reaperProgram.empty())
      return true;

   std::vector<std::string> args;
   args.push_back("--global-sessions-dir");
   args.push_back(activeSessionsDir.absolutePath());
   args.push_back("--shared-storage-path");
   args.push_back(options().getOverlayOption(kSessionSharedStoragePath));
   args.push_back("--server-multiple-sessions");
   args.push_back(options().getOverlayOption(kServerMultiSession));
   args.push_back("--launcher-sessions-enabled");
   args.push_back(launcherSessionsEnabled() ? "1" : "0");

   system::Options env;
   env.push_back(std::make_pair(kServerRpcSecretEnvVar, s_rpcSecret));

   system::ProcessOptions processOptions;
   processOptions.environment = env;

   system::ProcessCallbacks callbacks;

   // temporarily raise our privilege level so we can spawn
   // a process as root. this allows the proc to read folders
   // that are only readable by their own users
   if (!obtainRootPriv())
      return true;

   process_supervisor::runProgram(reaperProgram, args, processOptions, callbacks);

   // restore our unprivileged state
   dropRootPriv();

   return true;
}

} // anonymous namespace

Error initialize()
{
   // create global sessions directory
   FilePath activeSessionsDir = getGlobalSessionsDir();
   if (!activeSessionsDir.exists())
   {
      Error error = activeSessionsDir.ensureDirectory();
      if (error)
      {
         LOG_ERROR(error);
      }
      else
      {
         error = system::changeFileMode(activeSessionsDir, system::EveryoneReadWriteExecuteMode);
         if (error)
            LOG_ERROR(error);
      }
   }

   // schedule callback to check for timed out sessions
   // that should be killed
   scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
      new PeriodicCommand(boost::posix_time::minutes(30),
                          boost::bind(deleteStaleSessions),
                          false)));   

   // initialize socket rpc so we can send distributed events
   Error error = key_file::readSecureKeyFile("session-rpc-key", &s_rpcSecret);
   if (error)
      return error;

   error = server_core::socket_rpc::initializeSecret(s_rpcSecret);
   if (error)
      return error;

   ExecBlock exec;
   exec.addFunctions()
      (server::activation::initialize)
      (server::multi_session::initialize)
      (server::workspaces::initialize)
      (server::load_balancer::initialize)
      (boost::bind(&PasswordManager::initialize, &passwordManager()))
      (server::health_check::initialize)
      (server::admin::initialize)
      (server::monitor::initialize)
      (server::nginx::initialize)
      (server::session_launcher::initialize)
      (server::proxy_auth::initialize)
      (server::google_auth::oauth::initialize)
      (server::session_exec::initialize)
      (server::shared_storage::initialize)
      (server::user_profiles::initialize)
      (server::r_versions::initialize)
      (server::session_rpc::initialize)
      (server::acls::initialize)
      (server::distributed_events::initialize)
      (server::job_launcher::initialize);
   return exec.execute();
}

Error startup()
{
   // restrict core dumps when using PAM sessions (guard shared secrets 
   // and passwords in memory)
   if (getServerBoolOption(kAuthPamSessionsEnabled))
   {
      Error error = core::system::restrictCoreDumps();
      if (error)
         LOG_ERROR(error);
   }

   server::processMonitor().runProcesses();

   Error error = server::session_rpc::startup();
   if (error)
      LOG_ERROR(error);

   return Success();
}

Error reloadConfiguration()
{  
   // currently only load balancer configuration reload is supported
   //
   // add additional logging that the configuration reload is happening
   // if we ever add configuration reload support to other files
   Error error = load_balancer::reloadConfiguration();
   if (error)
      LOG_ERROR(error);

   return error;
}

void shutdown()
{
   // restore priv for shutdown sequence
   if (core::system::realUserIsRoot())
   {
      Error error = core::system::restorePriv();
      if (error)
         LOG_ERROR(error);
   }

   server::processMonitor().terminateProcesses(
                                 boost::posix_time::milliseconds(500));
}

bool requireLocalR()
{
   return !getServerBoolOption(kLauncherSessionsEnabled);
}

} // namespace overlay
} // namespace server
} // namespace rstudio
