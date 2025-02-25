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

#include"AdminUi.hpp"

#include "../ServerAdmin.hpp"

#include <core/LogOptions.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/ChunkProxy.hpp>

#include <shared_core/Error.hpp>

#include <server/ServerPaths.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerProcessMonitor.hpp>

using namespace rstudio::core;

namespace rstudio::server::admin_ui {

namespace {
static constexpr const char* kAdminServiceSocketPathEnvVar =
    "WORKBENCH_ADMIN_SOCKET_PATH";
static constexpr const char* kWorkbenchServiceUserEnvVar =
    "WORKBENCH_SERVICE_USER";
static constexpr const char* kAdminServiceSocket = "workbench-admin.socket";
static constexpr const char* kAdminApiConfigUri = "/api/config";

void registerWorkbenchAdminProcess()
{
   core::system::Options env;
   log::forwardLogOptionsEnvVars(&env);

   env.emplace_back(
       kAdminServiceSocketPathEnvVar,
       serverTmpDir().completeChildPath(kAdminServiceSocket).getAbsolutePath());

   const auto serverUser = options().serverUser();

   env.emplace_back(
       kWorkbenchServiceUserEnvVar, serverUser);

   FilePath workbenchAdminPath = getServerPathOption(kWorkbenchAdminPath);
   processMonitor().registerProcess(
       workbenchAdminPath, {}, env, true);
}

void proxyAdminApiRequest(
    const std::string& userIdentifier,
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
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
       new http::LocalStreamAsyncClient(
           ptrConnection->ioContext(),
           serverTmpDir().completeChildPath(kAdminServiceSocket)));


   pClient->request().assign(ptrConnection->request());
   admin::setAdminUserProxyHeaders(adminUser, pClient);

   const auto chunkProxy = boost::make_shared<http::ChunkProxy>(ptrConnection);
   chunkProxy->proxy(pClient);
   const auto handleResponse = [ptrConnection](const http::Response& response)
   { ptrConnection->writeResponse(response); };
   const auto handleError = [](const Error& error) { LOG_ERROR(error); };
   pClient->execute(handleResponse, handleError);
}
} // anonymous namespace

Error initialize()
{
   uri_handlers::add(kAdminApiConfigUri,
                      auth::secureAsyncHttpHandler(proxyAdminApiRequest, true, true, false));
   registerWorkbenchAdminProcess();
   return Success();
}

} // namespace rstudio::server::admin_ui
