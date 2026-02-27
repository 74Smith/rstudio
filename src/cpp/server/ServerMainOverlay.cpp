/*
 * ServerMainOverlay.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <boost/bind/bind.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/Exec.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/http/Request.hpp>
#include <core/LogOptions.hpp>
#include <core/r_util/RUserData.hpp>
#include <server_core/AuditDatabase.hpp>
#include <server_core/SecureKeyFile.hpp>
#include <server_core/ServerDatabase.hpp>
#include <core/SocketRpc.hpp>
#include <shared_core/system/encryption/EncryptionConfiguration.hpp>

#include <monitor/MonitorConstants.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/ServerProcessSupervisor.hpp>
#include <server/ServerScheduler.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPasswordManager.hpp>
#include <server/ServerPaths.hpp>

#include <server/session/ServerSessionRpc.hpp>
#include <server/session/SessionRefreshTokenManager.hpp>
#include <server/session/ServerSessionProjectStorage.hpp>

#include <session/SessionScopes.hpp>

#include "ServerActivation.hpp"
#include "ServerAdmin.hpp"
#include "admin_ui/AdminUi.hpp"
#include "audited_jobs/ServerAuditedJobs.hpp"
#include "databricks/ServerDatabricksAuth.hpp"
#include "external_apps/ServerAppRoles.hpp"
#include "oauth_integrations/ServerOauthIntegrations.hpp"
#include "snowflake/ServerSnowflakeAuth.hpp"
#include "runtimes/RuntimesRpc.hpp"
#include "ServerDistributedEvents.hpp"
#include "ServerSessionCollabEdit.hpp"
#include "ServerNginx.hpp"
#include "ServerSessionLauncher.hpp"
#include "ServerMonitor.hpp"
#include "ServerMetrics.hpp"
#include "user_service/UserService.hpp"
#include "auth/api/TokenServiceRpc.hpp"
#include "ServerHealthCheck.hpp"
#include "ServerSessionExec.hpp"
#include "ServerSharedStorage.hpp"
#include "ServerUserProfiles.hpp"
#include "ServerMultiSession.hpp"
#include "ServerPyVersions.hpp"
#include "ServerRVersions.hpp"
#include "ServerAcls.hpp"
#include "ServerJobLauncher.hpp"
#include "ServerJobLauncherRpc.hpp"
#include "load_balancer/LoadBalancer.hpp"
#include "workspaces/Workspaces.hpp"
#include "workbench-api/WorkbenchApi.hpp"

#include <server/auth/ServerAuthCommon.hpp>
#include <server/gatekeeper/FeatureGating.hpp>
#include <server/jupyter/Jupyter.hpp>
#include <server/code_server/CodeServer.hpp>
#include <server/vscode/VSCode.hpp>
#include <server/vscode/VSCodeDb.hpp>
#include <server/code_server/CodeServerDb.hpp>
#include <server/positron/Positron.hpp>
#include <server/positron/PositronDb.hpp>
#include <server/ServerUriHandlers.hpp>

#include "proxied_auth/ServerProxyAuth.hpp"
#include "openid_auth/ServerOpenIDAuth.hpp"
#include "saml_auth/ServerSAMLAuth.hpp"
#include "ppm/PPMClient.hpp"

#include <core/system/System.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace overlay {

namespace {

std::string s_rpcSecret;

Error verifySessionsEnabled()
{
   bool someSessionsEnabled =
      vscode::options().enabled() || 
      jupyter::options().labsEnabled() ||
      jupyter::options().notebooksEnabled() ||
      options().getOverlayOption(kRStudioProSessionsEnabled) == "1";

   if (!someSessionsEnabled)
   {
      LOG_ERROR_MESSAGE("All session types are disabled. Users will not be able to start sessions. "
         "Please enable JupyterLab, Jupyter Notebook, RStudio Pro, and/or VS Code Sessions by setting "
         "labs-enabled=1 in jupyter.conf, notebooks-enabled=1 in jupyter.conf, rstudio-pro-sessions-enabled=1 "
         "in rserver.conf, or enabled=1 in vscode.conf, respectively.");
   }

   return Success();
}

FilePath getGlobalSessionsDir()
{
   FilePath rootDir = FilePath(options().getOverlayOption(kSessionSharedStoragePath));
   if (rootDir.isEmpty())
      rootDir = serverTmpDir();

   FilePath activeSessionsDir = rootDir.completeChildPath("sessions");
   return activeSessionsDir;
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
   args.push_back(activeSessionsDir.getAbsolutePath());
   args.push_back("--shared-storage-path");
   args.push_back(options().getOverlayOption(kSessionSharedStoragePath));
   args.push_back("--server-multiple-sessions");
   args.push_back(options().getOverlayOption(kServerMultiSession));
   args.push_back("--launcher-sessions-enabled");
   args.push_back(job_launcher::launcherSessionsEnabled() ? "1" : "0");
   args.push_back("--session-use-file-storage");
   args.push_back(options().sessionUseFileStorage() ? "1" : "0");

   system::Options env;
   env.push_back(std::make_pair(kServerRpcSecretEnvVar, s_rpcSecret));
   env.push_back(std::make_pair(kServerTmpDirEnvVar, serverTmpDir().getAbsolutePath()));
   env.push_back(std::make_pair(kServerRpcSocketPathEnvVar, serverRpcSocketPath().getAbsolutePath()));
   env.push_back(std::make_pair(kServerLocalSocketPathEnvVar, serverLocalSocketPath().getAbsolutePath()));
   env.push_back(std::make_pair(kSessionTmpDirEnvVar, sessionTmpDir().getAbsolutePath()));

   core::system::xdg::forwardXdgEnvVars(&env);
   log::forwardLogOptionsEnvVars(&env);

   system::ProcessOptions processOptions;
   processOptions.environment = env;

   system::ProcessCallbacks callbacks;

   process_supervisor::runProgram(reaperProgram, args, processOptions, callbacks);

   return true;
}

void checkAuthHandler(const http::Request& request,
                      http::Response* pResponse)
{
   if (request.queryParamValue("refresh") != "1")
   {
      // remove automatically refreshed auth headers
      pResponse->removeHeader("Set-Cookie");
   }

   pResponse->setStatusCode(http::status::Ok);
}

void getDesktopSessionLaunchInfo(const http::Request& request,
                                 http::Response* pResponse)
{
   json::JsonRpcResponse response;

   json::Object responseObj;
   responseObj["minDesktopVersionSupported"] = "1.3.200";

   response.setResult(responseObj);
   json::setJsonRpcResponse(response, pResponse);
}

void loadStateHandler(const http::Request& request,
                      http::Response* pResponse)
{
   std::string username = auth::common::getUserIdentifier(request);
   if (username.empty())
   {
      // getUserIdentifier returns empty string if somethings goes wrong
      // ie missing fields, invalid HMAC, expired cookie, etc.
      Error error(boost::system::errc::permission_denied,
                  "Invalid request for load state handler",
                  ERROR_LOCATION);
      json::setJsonRpcError(error, pResponse);
      LOG_ERROR(error);
      return;
   }


   boost::scoped_ptr<code_server::Product> pProduct;
   if (request.handlerPrefix() == "/workspaces/load_vscode_state")
   {
      pProduct.reset(new code_server::Product(code_server::Product::VSCode));
   }
   else if (request.handlerPrefix() == "/workspaces/load_positron_state")
   {
      pProduct.reset(new code_server::Product(code_server::Product::Positron));
   }
   boost::shared_ptr<rstudio::core::database::IConnection> dbConnection;
   code_server::IndexedDbMap dbMap(new std::map<std::string, std::string>());
   if (request.handlerPrefix() == "/workspaces/load_vscode_state")
   {
      LOG_DEBUG_MESSAGE("VS Code state request for " + username);
      Error error = vscode::getConnection(&dbConnection, "VS Code state request");
      if (error)
      {
         json::setJsonRpcError(error, pResponse, true);
         LOG_ERROR(error);
         return;
      }
      error = vscode::selectState(username, dbMap, dbConnection);
      if (error)
      {
         json::setJsonRpcError(error, pResponse, true);
         LOG_ERROR(error);
         return;
      }
      // Release the request's connection back to the pool before launching the cleanup thread.
      // The cleanup thread will acquire its own connection to avoid holding a pooled connection
      // across an async boundary, which can starve the pool under load.
      thread::safeLaunchThread([username]()
      {
         boost::shared_ptr<rstudio::core::database::IConnection> cleanupConn;
         Error error = vscode::getConnection(&cleanupConn, "VS Code state cleanup");
         if (error)
         {
            LOG_ERROR(error);
            return;
         }
         vscode::cleanupStateForUser(username, cleanupConn);
      });
   }
   else if (request.handlerPrefix() == "/workspaces/load_positron_state")
   {
      LOG_DEBUG_MESSAGE("Positron state request for " + username);
      Error error = positron::getConnection(&dbConnection, "Positron state request");
      if (error)
      {
         json::setJsonRpcError(error, pResponse, true);
         LOG_ERROR(error);
         return;
      }
      error = positron::selectState(username, dbMap, dbConnection);
      if (error)
      {
         json::setJsonRpcError(error, pResponse, true);
         LOG_ERROR(error);
         return;
      }
      // Release the request's connection back to the pool before launching the cleanup thread.
      // The cleanup thread will acquire its own connection to avoid holding a pooled connection
      // across an async boundary, which can starve the pool under load.
      thread::safeLaunchThread([username]()
      {
         boost::shared_ptr<rstudio::core::database::IConnection> cleanupConn;
         Error error = positron::getConnection(&cleanupConn, "Positron state cleanup");
         if (error)
         {
            LOG_ERROR(error);
            return;
         }
         positron::cleanupStateForUser(username, cleanupConn);
      });
   }

   json::Object indexedDbs;
   for (const auto& entry : *dbMap)
   {
      indexedDbs[entry.first] = entry.second;
   }
   json::JsonRpcResponse response;
   response.setResult(indexedDbs);
   json::setJsonRpcResponse(response, pResponse);
}

} // anonymous namespace

Error initialize(const boost::optional<system::User>& serverUser)
{
   if (system::crypto::getMaximumEncryptionVersion() < system::crypto::getMinimumEncryptionVersion())
   {
      return Error(boost::system::errc::invalid_argument,
                   "Encryption version error: Max encryption version (" + \
                   std::to_string(system::crypto::getMaximumEncryptionVersion()) + \
                   ") larger than minimum encryption version (" + \
                   std::to_string(system::crypto::getMinimumEncryptionVersion()) + ").",
                   ERROR_LOCATION);
   }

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
         error = activeSessionsDir.changeFileMode(FileMode::ALL_READ_WRITE_EXECUTE);
         if (error)
            LOG_ERROR(error);
      }
   }

   // initialize important environment variables
   core::system::setenv(kServerTmpDirEnvVar, serverTmpDir().getAbsolutePath());
   core::system::setenv(kServerRpcSocketPathEnvVar, serverRpcSocketPath().getAbsolutePath());
   core::system::setenv(kServerLocalSocketPathEnvVar, serverLocalSocketPath().getAbsolutePath());
   core::system::setenv(kMonitorSocketPathEnvVar, monitorSocketPath().getAbsolutePath());

   // schedule callback to check for timed out sessions
   // that should be killed
   int sessionReaperMinutes = core::safe_convert::stringTo<int>(
      options().getOverlayOption(kServerSessionReaperRunMinutes), 30);
   scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
      new PeriodicCommand(boost::posix_time::minutes(sessionReaperMinutes),
                          boost::bind(deleteStaleSessions),
                          false)));

   int timeoutSecs = getServerIntOption(kStreamingConnectionTimeoutSeconds, 300);
   if (job_launcher::launcherSessionsEnabled(false) && timeoutSecs > 0)
   {
      LOG_DEBUG_MESSAGE("Timing out streaming connections every: " + std::to_string(timeoutSecs) + "s");
      scheduler::addCommand(boost::shared_ptr<ScheduledCommand>(
         new PeriodicCommand(boost::posix_time::seconds(timeoutSecs),
                             boost::bind(job_launcher::rpc::deleteStaleStreams),
                             false)));
   }

   // special endpoint to check/refresh auth
   uri_handlers::addBlocking("/check_auth",
                            server::auth::secureHttpHandler(boost::bind(checkAuthHandler, _2, _3),
                                                            false));

   // special endpoint to load vs code state on login
   uri_handlers::addBlocking("/workspaces/load_vscode_state",
                            server::auth::secureHttpHandler(boost::bind(loadStateHandler, _2, _3),
                                                            true));
   // special endpoint to load positron state on login
   uri_handlers::addBlocking("/workspaces/load_positron_state",
                            server::auth::secureHttpHandler(boost::bind(loadStateHandler, _2, _3),
                                                            true));

   // desktop server session launching info endpoint
   uri_handlers::addBlocking("/desktop/session_launch_info",
                             getDesktopSessionLaunchInfo);

   std::string configFile = getServerStringOption(kAuditDatabaseConfigFile);

   ExecBlock exec;
   exec.addFunctions()
      (server::activation::initialize)
      (server::gatekeeper::initialize)
      (server::multi_session::initialize)
      (server::workspaces::initialize)
      (server::job_launcher::initialize)
      (server::load_balancer::initialize)
      (boost::bind(&PasswordManager::initialize, &passwordManager()))
      (server::health_check::initialize)
      (server::admin::initialize)
      (server::admin_ui::initialize)
      (server::monitor::initialize)
      (server::nginx::initialize)
      (server::auth::api::initialize)
      (server::user_service::initialize)
      (server::session_launcher::initialize)
      (server::proxy_auth::initialize)
      (server::openid_auth::initialize)
      (server::saml_auth::initialize)
      (server::session_exec::initialize)
      (server::shared_storage::initialize)
      (server::user_profiles::initialize)
      (server::py_versions::initialize)
      (server::r_versions::initialize)
      (server::acls::initialize)
      (server::distributed_events::initialize)
      (server::collab::initialize)
      (server::jupyter::initialize)
      (server::api::initialize)
      (server::code_server::initialize)
      (server::vscode::initialize)
      (server::positron::initialize)
      (server::session::rpc_refresh::initialize)
      (server::session::project_storage::initialize)
      (metrics::initialize)
      (databricks::initialize)
      (snowflake::initialize)
      (oauth_integrations::initialize)
      (external_apps::initialize)
      (audited_jobs::initialize)
      (runtimes::initialize)
      (ppm::initialize)
      (boost::bind(server_core::database::audit::initialize, configFile, serverUser))
      (verifySessionsEnabled);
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

bool reloadConfiguration()
{
   bool success = true;

   if (!load_balancer::reloadConfiguration())
      success = false;

   if (!nginx::reloadConfiguration())
      success = false;

   if (!r_versions::reloadConfiguration())
      success = false;

   if (!activation::reloadConfiguration())
      success = false;

   if (!databricks::reloadConfiguration())
      success = false;

   if (!snowflake::reloadConfiguration())
      success = false;

   return success;
}

void startShutdown()
{
   // Don't restart any processes we try to terminate after this point
   server::processMonitor().stopMonitor();
}

std::set<std::string> interruptProcs()
{
   std::set<std::string> interruptProcs = {
      "rserver-admin",
      "rserver-http",
      "workbench-user-service",
      "rserver-openid",
      "rserver-saml",
      "rworkspaces",
      "workbench-admin",
   };
   return interruptProcs;
}

bool filterOrphanedProcs(core::system::ProcessInfo pinfo)
{
   // Looking for orphaned procs, i.e. where rserver-launcher died before rserver and rworkspaces
   // reparented to '1'. For caution, ignoring system procs since and procs added here
   // will get terminated. Not including legacy rsessions because they have state and don't
   // want to break a behavior people might be relying on.
   if (pinfo.ppid != 1 || pinfo.uid_ < server::options().authMinimumUserId())
      return false;

   if (pinfo.exe.find("rworkspaces") != std::string::npos)
      return true;

   return false;
}


void addProcsToShutdown(std::vector<core::system::ProcessInfo> *pChildren)
{
   Error error = core::system::processInfo("", pChildren, true, filterOrphanedProcs, false);
   if (error)
      LOG_ERROR(error);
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

bool isLoadBalanced()
{
  return load_balancer::isLoadBalanced();
}
} // namespace overlay
} // namespace server
} // namespace rstudio
