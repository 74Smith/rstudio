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


#include <server/ServerProcessMonitor.hpp>

#include <server/ServerPasswordManager.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "ServerActivation.hpp"
#include "ServerAdmin.hpp"
#include "ServerDistributedEvents.hpp"
#include "ServerNginx.hpp"
#include "ServerLauncher.hpp"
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
#include "load_balancer/LoadBalancer.hpp"
#include "workspaces/Workspaces.hpp"

#include "google_auth/ServerGoogleOAuth.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace server {
namespace overlay {

Error initialize()
{
   ExecBlock exec;
   exec.addFunctions()
      (server::multi_session::initialize)
      (server::workspaces::initialize)
      (server::load_balancer::initialize)
      (server::activation::initialize)
      (boost::bind(&PasswordManager::initialize, &passwordManager()))
      (server::health_check::initialize)
      (server::admin::initialize)
      (server::monitor::initialize)
      (server::nginx::initialize)
      (server::launcher::initialize)
      (server::proxy_auth::initialize)
      (server::google_auth::oauth::initialize)
      (server::session_exec::initialize)
      (server::shared_storage::initialize)
      (server::user_profiles::initialize)
      (server::r_versions::initialize)
      (server::session_rpc::initialize)
      (server::acls::initialize)
      (server::distributed_events::initialize);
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

} // namespace overlay
} // namespace server
} // namespace rstudio
