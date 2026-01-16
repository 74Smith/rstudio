/*
 * AdminUi.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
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

#include "AdminUi.hpp"

#include "AdminUiVars.hpp"

#include "../ServerAdmin.hpp"
#include "../load_balancer/LoadBalancer.hpp"

#include <core/LogOptions.hpp>
#include <core/Thread.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/ChunkProxy.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/LocalStreamBlockingClient.hpp>
#include <core/system/Container.hpp>
#include <core/system/Environment.hpp>
#include <core/system/Xdg.hpp>

#include <mutex>
#include <shared_mutex>

#include <boost/thread.hpp>

#include <shared_core/Error.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerAuthHandler.hpp>

using namespace rstudio::core;

namespace rstudio::server::admin_ui {

namespace {
static constexpr const char* kAdminServiceSocketPathEnvVar = "WORKBENCH_ADMIN_SOCKET_PATH";
static constexpr const char* kWorkbenchServiceUserEnvVar = "WORKBENCH_SERVICE_USER";
static constexpr const char* kAdminServiceSocket = "workbench-admin.socket";

static constexpr std::array kSupportedConfigFiles{"launcher.kubernetes.profiles.conf",
                                                  "launcher.kubernetes.resources.conf",
                                                  "launcher.slurm.profiles.conf",
                                                  "launcher.slurm.resources.conf",
                                                  "launcher.local.profiles.conf",
                                                  "launcher.local.resources.conf"};

static boost::optional<bool> enabled_ = boost::none;
static std::vector<ConfigCallback> s_configCallbacks;
static std::mutex s_configCallbackMutex;
static std::shared_mutex s_currentConfigMutex;
static core::Result<Config> s_currentConfig;

bool loadAdminConfig()
{
   const FilePath socketPath = serverTmpDir().completeChildPath(kAdminServiceSocket);
   if (!socketPath.exists())
      return false;

   http::Request request;
   request.setMethod("GET");
   const auto valuesEndpoint =
       std::string(kAdminApiConfigUri) + "/" + std::string(kAdminApiVersionUri) + "/values";
   request.setUri(valuesEndpoint);
   request.setHeader("Accept", "application/json");

   http::Response response;
   Error error = http::sendRequest(socketPath, request, &response);

   core::Result<Config> result;
   if (!error && response.statusCode() == http::status::Ok)
   {
      Config config;
      error = config.parseFromJson(response.body());
      if (error)
      {
         LOG_ERROR(error);
         result = core::Unexpected(error);
      }
      else
      {
         result = std::move(config);
         LOG_DEBUG_MESSAGE("Successfully loaded admin configuration");
      }
   }
   else if (!error)
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Failed to load admin configuration, received status code: " +
                              std::to_string(response.statusCode()),
                          ERROR_LOCATION);
      LOG_ERROR(error);
      result = core::Unexpected(error);
   }
   else
   {
      if (error.getCode() == boost::system::errc::connection_refused)
      {
         LOG_DEBUG_MESSAGE("Admin service not ready yet (connection refused), will retry later");
         return false;
      }
      LOG_ERROR(error);
      result = core::Unexpected(error);
   }
   {
      std::unique_lock<std::shared_mutex> lock(s_currentConfigMutex);
      s_currentConfig = result;
   }

   std::lock_guard<std::mutex> lock(s_configCallbackMutex);
   for (const auto& callback : s_configCallbacks)
   {
      callback(result);
   }

   return true;
}

void registerWorkbenchAdminProcess(const bool readOnlyMode = false)
{
   std::vector<std::string> args;
   if (readOnlyMode)
   {
      args.push_back("--read-only");
   }
   core::system::Options env;
   log::forwardLogOptionsEnvVars(&env);

   const auto socketPath = serverTmpDir().completeChildPath(kAdminServiceSocket);

   if (socketPath.exists())
   {
      const auto error = socketPath.remove();
      if (error)
         LOG_ERROR(error);
   }

   env.emplace_back(kAdminServiceSocketPathEnvVar, socketPath.getAbsolutePath());

   const auto rstudioConfigDir = core::system::getenv("RSTUDIO_CONFIG_DIR");
   if (!rstudioConfigDir.empty())
   {
      env.emplace_back("RSTUDIO_CONFIG_DIR", rstudioConfigDir);
   }

   const auto xdgConfigDirs = core::system::getenv("XDG_CONFIG_DIRS");
   if (!xdgConfigDirs.empty())
   {
      env.emplace_back("XDG_CONFIG_DIRS", xdgConfigDirs);
   }

   const auto serverUser = options().serverUser();

   env.emplace_back(kWorkbenchServiceUserEnvVar, serverUser);

   FilePath workbenchAdminPath = getServerPathOption(kWorkbenchAdminPath);

   // Use a callback to detect when the admin process is ready to accept connections at startup.
   // The process monitor invokes this callback repeatedly until the config is successfully loaded,
   // handling the async nature of process startup and socket availability. Once the config loads,
   // we notify any registered config callbacks (via registerConfigCallback) so other server
   // components can initialize themselves based on the admin configuration without polling or tight
   // coupling.
   auto onAdminProcessReady = [](core::system::ProcessOperations& processOps) -> bool
   {
      static auto done = false;
      if (!done)
         done = loadAdminConfig();
      return true; // Continue monitoring the process
   };

   processMonitor().registerProcess(workbenchAdminPath, args, env, true, onAdminProcessReady);
}

void proxyAdminApiRequest(const std::string& userIdentifier,
                          boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   const auto adminUserResult = admin::validateAdminRequest(userIdentifier);
   if (!adminUserResult)
   {
      ptrConnection->response().setStatusCode(http::status::Forbidden);
      ptrConnection->response().setBody("Forbidden");
      ptrConnection->writeResponse();
      return;
   }

   const auto adminUser = adminUserResult.get();
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(new http::LocalStreamAsyncClient(
       ptrConnection->ioContext(), serverTmpDir().completeChildPath(kAdminServiceSocket)));

   pClient->request().assign(ptrConnection->request());
   admin::setAdminUserProxyHeaders(adminUser, pClient);

   const auto chunkProxy = boost::make_shared<http::ChunkProxy>(ptrConnection);
   chunkProxy->proxy(pClient);
   const auto handleResponse = [ptrConnection](const http::Response& response)
   { ptrConnection->writeResponse(response); };
   const auto handleError = [](const Error& error) { LOG_ERROR(error); };
   pClient->execute(handleResponse, handleError);
}

void proxyAdminUiRequest(const std::string& userIdentifier,
                         boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   const auto adminUserResult = admin::validateAdminRequest(userIdentifier);
   if (!adminUserResult)
   {
      admin::showErrorPage(userIdentifier,
                           "Unauthorized",
                           "You are not authorized to view the page",
                           http::status::Unauthorized,
                           ptrConnection->request(),
                           ptrConnection->response());
      ptrConnection->writeResponse();
      return;
   }

   const auto adminUser = adminUserResult.get();
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(new http::LocalStreamAsyncClient(
       ptrConnection->ioContext(), serverTmpDir().completeChildPath(kAdminServiceSocket)));

   http::Request adminUiRequest;
   adminUiRequest.assign(ptrConnection->request());
   pClient->request().assign(adminUiRequest);

   admin::setAdminUserProxyHeaders(adminUser, pClient);

   const auto chunkProxy = boost::make_shared<http::ChunkProxy>(ptrConnection);
   chunkProxy->proxy(pClient);
   const auto handleResponse = [ptrConnection](const http::Response& response)
   { ptrConnection->writeResponse(response); };
   const auto handleError = [](const Error& error) { LOG_ERROR(error); };
   pClient->execute(handleResponse, handleError);
}

bool shouldEnableAdminUi()
{
   bool shouldEnable = true;
   if (load_balancer::isLoadBalanced())
   {
      LOG_INFO_MESSAGE("Admin UI is not currently supported in load-balanced "
                       "configurations.");
      shouldEnable = false;
   }

   for (const auto configFile : kSupportedConfigFiles)
   {
      const auto configPath = core::system::xdg::systemConfigFile(configFile);
      if (configPath.exists())
      {
         bool isWriteable;
         if (const auto error = configPath.isWriteable(isWriteable))
         {
            LOG_INFO_MESSAGE("Admin UI is not available, error checking write "
                             "permissions for config file: " +
                             error.getMessage());
            shouldEnable = false;
         }
         else if (!isWriteable)
         {
            LOG_INFO_MESSAGE("Admin UI is not available, the configuration file " +
                             configPath.getAbsolutePath() + " is read-only.");
            shouldEnable = false;
         }
      }
   }
   if (core::system::container::isRunningInContainer())
   {
      LOG_INFO_MESSAGE("Admin UI is not currently supported in containerized "
                       "configurations.");
      shouldEnable = false;
   }
   return shouldEnable;
}
} // anonymous namespace

bool enabled()
{
   if (enabled_.is_initialized())
   {
      return enabled_.get();
   }
   const auto adminEnabled = getServerBoolOption(kAdminEnabled);
   const auto shouldEnable = shouldEnableAdminUi();
   const auto forceEnabled = getServerBoolOption(kForceAdminUiEnabled);
   enabled_ = adminEnabled && (shouldEnable || forceEnabled);
   return enabled_.get();
}

const core::Result<Config>& getConfig()
{
   std::shared_lock<std::shared_mutex> lock(s_currentConfigMutex);
   return s_currentConfig;
}

void registerConfigCallback(const ConfigCallback& callback)
{
   std::lock_guard<std::mutex> lock(s_configCallbackMutex);
   s_configCallbacks.push_back(callback);
}

Error initialize()
{
   const auto shouldEnable = shouldEnableAdminUi();
   const auto forceEnabled = getServerBoolOption(kForceAdminUiEnabled);
   auto readOnly = false;
   if (enabled())
   {
      uri_handlers::add(kAdminApiConfigUri,
                        auth::secureAsyncHttpHandler(proxyAdminApiRequest, true, true, false));
      uri_handlers::add(kAdminUiConfigUri,
                        auth::secureAsyncHttpHandler(proxyAdminUiRequest, true, true, false));
   }
   else
   {
      LOG_INFO_MESSAGE("Disabling Admin UI.");
      readOnly = true;
      const auto disabledMessage = shouldEnable || forceEnabled
                                       ? "Admin UI is disabled. Enable it by setting "
                                         "admin-enabled=1 in the server configuration file."
                                       : "Admin UI is disabled. Consult the Posit Workbench "
                                         "server logs for more information.";
      uri_handlers::add(
          kAdminApiConfigUri,
          auth::secureAsyncHttpHandler(
              [disabledMessage](const std::string& userIdentifier,
                                boost::shared_ptr<http::AsyncConnection> ptrConnection)
              {
                 ptrConnection->response().setStatusCode(http::status::NotFound);
                 ptrConnection->response().setBody(disabledMessage);
                 ptrConnection->writeResponse();
              },
              true,
              true,
              false));
      if (shouldEnable || forceEnabled)
      {
         uri_handlers::addBlocking(kAdminUiConfigUri,
                                   auth::secureHttpHandler(admin::handleAdminDisabled, true));
      }
      else
      {
         uri_handlers::add(
             kAdminUiConfigUri,
             auth::secureAsyncHttpHandler(
                 [disabledMessage](const std::string& userIdentifier,
                                   boost::shared_ptr<http::AsyncConnection> ptrConnection)
                 {
                    admin::showErrorPage(userIdentifier,
                                         "Admin UI is disabled",
                                         disabledMessage,
                                         http::status::NotFound,
                                         ptrConnection->request(),
                                         ptrConnection->response());
                    ptrConnection->writeResponse();
                 },
                 true,
                 true,
                 false));
      }
   }
   registerWorkbenchAdminProcess(readOnly);
   return Success();
}

} // namespace rstudio::server::admin_ui
