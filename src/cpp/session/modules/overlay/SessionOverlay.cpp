/*
 * SessionOverlay.cpp
 *
 * Copyright (C) 2009-19 by RStudio, PBC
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

#include "SessionOverlay.hpp"

#include <core/DistributedEvents.hpp>
#include <shared_core/Error.hpp>
#include <core/Exec.hpp>
#include <core/http/URL.hpp>
#include <core/SocketRpc.hpp>

#include "SessionCollabEdit.hpp"
#include "SessionCollabNotebook.hpp"
#include "MultiSession.hpp"
#include "MultiVersion.hpp"
#include "ProjectUsers.hpp"
#include "ProjectSharing.hpp"
#include "ConsoleAudit.hpp"
#include "TutorialApi.hpp"
#include "JobLauncher.hpp"

#include <monitor/MonitorClient.hpp>

#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/SessionServerRpc.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace session {  
namespace modules {
namespace overlay {

namespace {

// io_service for performing monitor work on the thread
boost::asio::io_service s_ioService;

void monitorWorkerThreadFunc()
{
   boost::asio::io_service::work work(s_ioService);
   s_ioService.run();
}

} // anonymous namespace

void deliverDistributedEvent(const DistributedEvent& event)
{
   module_context::events().onDistributedEvent(event);
}

Error initializeDistributedEvents()
{
   // register two endpoints for RPC - one invokable only from the server
   // and one reachable as an "RPC" for use by remote desktop
   Error error = module_context::registerUriHandler(kDistributedEventsEndpoint,
                                                    distributed_events::fireDistributedEvent);

   if (error)
      return error;

   error = module_context::registerUriHandler("/rpc" kDistributedEventsEndpoint,
                                              distributed_events::fireDistributedEvent);
   if (error)
      return error;

   error = distributed_events::initialize(deliverDistributedEvent);
   if (error)
      return error;

   return Success();
}

Error initialize()
{
   using namespace rstudio::core;

   ExecBlock initialize;
   initialize.addFunctions()
         (modules::collab::initialize)
         (modules::collab::notebook::initialize)
         (modules::multi_session::initialize)
         (modules::multi_version::initialize)
         (socket_rpc::initialize)
         (modules::project_users::initialize)
         (modules::project_sharing::initialize)
         (modules::audit::console::initialize)
         (modules::tutorial_api::initialize)
         (modules::job_launcher::initialize)
         (initializeDistributedEvents)
         (server_rpc::initialize);

   return initialize.execute();
}

bool isSuspendable()
{
   return modules::collab::isSuspendable();
}

bool launcherJobsFeatureDisplayed()
{
   return modules::job_launcher::launcherJobsFeatureDisplayed();
}

void streamLauncherOutput(const std::string& jobId,
                          bool listening)
{
   return modules::job_launcher::streamOutput(jobId, listening);
}

int verifyInstallation()
{
   if (!options().getBoolOverlayOption(kLauncherSessionOption))
      return EXIT_SUCCESS;

   // make sure we can connect back to rserver to ensure RPCs will work properly
   json::Value result;
   json::JsonRpcResponse response;
   Error error = server_rpc::invokeServerRpc("/job_launcher_rpc/test", json::Object(), &result);
   if (error ||
       !json::JsonRpcResponse::parse(result, &response) ||
       !response.result().isBool() ||
       !response.result().getBool())
   {
      LOG_ERROR_MESSAGE("Cannot connect to rserver endpoint");
      LOG_ERROR(error);
      return SESSION_EXIT_INVALID_RPC_CONFIG;
   }

   return EXIT_SUCCESS;
}

void initMonitorClient(boost::asio::io_service& ioService)
{
   // construct the HTTP path to rserver
   // we will send all traffic directly to it, which will proxy through to the local
   // unix domain socket of the monitor for us
   std::string serverAddress = options().getOverlayOption(kRServerAddress);

   if (serverAddress.empty())
   {
      // considering we are running as a launcher session, the server address should never
      // be empty (except for misconfiguration)
      //
      // we will simply fallback to creating a regular unix domain monitor client,
      // though the data is not likely to reach its destination
      monitor::initializeMonitorClient(core::system::getenv(kMonitorSocketPathEnvVar),
                                       core::system::getenv(kRstudioRpcCookieEnvVar),
                                       s_ioService,
                                       false);
   }
   else
   {
      http::URL url(serverAddress);

      if (!url.isValid())
      {
         // not a valid url - we assume this is just a hostname or IP address
         std::string tcpPort = options().getOverlayOption(kRServerTcpPort);
         monitor::initializeMonitorClient(serverAddress,
                                          tcpPort,
                                          false,
                                          false,
                                          "/monitor",
                                          core::system::getenv(kRstudioRpcCookieEnvVar),
                                          s_ioService);
      }
      else
      {
         // valid url - use the host but use the monitor port instead of the session port
         monitor::initializeMonitorClient(url.hostname(),
                                          url.portStr(),
                                          url.protocol() == "https",
                                          options().getOverlayOption(kRServerVerifySslCerts) == "1",
                                          url.path() + "/monitor",
                                          core::system::getenv(kRstudioRpcCookieEnvVar),
                                          s_ioService);
      }
   }

   // start the monitor work thread
   // we handle monitor http calls in a separate thread to ensure that calls
   // to the monitor (which are likely across machines and thus very expensive)
   // do not hamper the liveliness of the session as a whole
   core::thread::safeLaunchThread(monitorWorkerThreadFunc);
}

// NOTE: When adding new overlay methods for RStudio Server Pro, be sure
// to also provide appropriate implementations in SessionDesktopOverlay.cpp
// or Desktop Pro won't link.

} // namespace overlay
} // namespace modules
} // namespace session
} // namespace rstudio
