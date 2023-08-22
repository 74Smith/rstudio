/*
 * UserService.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#include "UserService.hpp"

#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/FileUtils.hpp>

#include <core/activation/Activation.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/ChunkProxy.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/system/Crypto.hpp>

#include <core/LogOptions.hpp>
#include <core/system/Environment.hpp>
#include <core/system/PosixSystem.hpp>
#include <core/system/PosixUser.hpp>
#include <core/FileSerializer.hpp>

#include <server_core/ServerDatabase.hpp>

#include <server/ServerConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerProcessMonitor.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server/session/ServerSessionRpc.hpp>

#include "NssConfig.hpp"
#include "NssToken.hpp"
#include "UserServiceRpc.hpp"
#include "IAuthTokenStore.hpp"
#include "AuthTokenStore.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace user_service {

namespace {

static constexpr const char* kUserServiceSocketPathEnvVar =
    "WORKBENCH_USER_SERVICE_SOCKET_PATH";
static constexpr const char* kUserServiceHomeDirRootEnvVar =
    "WORKBENCH_USER_SERVICE_HOME_DIR_ROOT";
static constexpr const char* kWorkbenchNssConfigPath =
    "/etc/rstudio/workbench_nss.conf";
static constexpr const char* kUserServiceSocket = "user-service.socket";
static constexpr const char* kUserServiceUri = "/scim/v2";
static constexpr size_t kUserServiceUriLength = strlen(kUserServiceUri);
static constexpr const char* kUserServiceGenerateTokenEndpoint =
    "/user_service/generate_token";
static constexpr const char* kUserServiceListTokensEndpoint =
    "/user_service/list_tokens";
static constexpr const char* kUserServiceRevokeTokenEndpoint =
    "/user_service/revoke_token";
    
IAuthTokenStore& tokenStore()
{
   static const auto getConnection = []() {
      return server_core::database::getConnection();
   };
   static AuthTokenStore store(getConnection);
   return store;
}

void registerUserServiceProcess()
{
   // pass user service args
   std::vector<std::string> args;
   args.push_back("serve");

   // user-service requires database.conf in order to locate the database
   // properly
   const std::string databaseConfigFile = options().databaseConfigFile();
   if (!databaseConfigFile.empty())
   {
      // I don't like this approach, since it means the user-service
      // also keeps track of a default value for this file, instead of us
      // just always passing in a truth for it
      args.push_back("--db-config-file");
      args.push_back(databaseConfigFile);
   }

   core::system::Options environment;
   core::system::xdg::forwardXdgEnvVars(&environment);
   log::forwardLogOptionsEnvVars(&environment);

   environment.push_back(std::make_pair(
       kUserServiceSocketPathEnvVar,
       serverTmpDir().completeChildPath(kUserServiceSocket).getAbsolutePath()));
   
   const auto homeDirRoot = getServerStringOption(kUserProvisioningHomeDirRoot);
   environment.push_back(
       std::make_pair(kUserServiceHomeDirRootEnvVar, homeDirRoot));

   // register the user service executable with the process monitor
   FilePath userServicePath = getServerPathOption(kUserServicePath);
   processMonitor().registerProcess(userServicePath, args, environment, false);
}

void proxyScimRequest(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   LOG_DEBUG_MESSAGE("Proxying SCIM request to user service");

   if(!tokenStore().validateRequest(ptrConnection->request()))
   {
      LOG_ERROR_MESSAGE("Invalid token in SCIM request");
      ptrConnection->response().setError(http::status::Unauthorized, "Invalid token");
      ptrConnection->writeResponse();
      return;
   }

   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
       new http::LocalStreamAsyncClient(
           ptrConnection->ioService(),
           serverTmpDir().completeChildPath(kUserServiceSocket)));

   http::Request userServiceRequest;
   userServiceRequest.assign(ptrConnection->request());
   userServiceRequest.setUri(
       ptrConnection->request().uri().substr(kUserServiceUriLength));

   pClient->request().assign(userServiceRequest);
   const auto chunkProxy = boost::make_shared<http::ChunkProxy>(ptrConnection);
   chunkProxy->proxy(pClient);
   const auto handleResponse = [ptrConnection](const http::Response& response)
   {
      ptrConnection->writeResponse(response);
   };
   const auto handleError = [](const Error& error)
   { LOG_ERROR(error); };
   pClient->execute(handleResponse, handleError);
}

bool validateConfig()
{
   // validate the user service nss config
   const FilePath nssConfigPath(kWorkbenchNssConfigPath);
   std::string nssConfigContents;
   auto valid = true;
   Error error = readStringFromFile(nssConfigPath, &nssConfigContents);
   if (error)
   {
      LOG_ERROR(error);
      valid = false;
   }

   // Only attempt to validate the config if we didn't already get an error
   if(!error)
   {
      error = nss::validateConfig(nssConfigContents);
      if (error)
      {
         LOG_ERROR(error);
         valid = false;
      }
   }

   if(!getServerBoolOption(kAuthPamSessionsEnabled))
   {
      LOG_ERROR_MESSAGE("auth-pam-sessions should be enabled for the user provisioning to enable creation of user home directories.");
      valid = false;
   }

   return valid;
}

} // anonymous namespace

Error initialize()
{
   // only register the user service if the config enables it and the nss config is valid
   if (getServerBoolOption(kUserProvisioningEnabled))
   {
      bool isValid = validateConfig();
      if (!isValid)
      {
         return systemError(boost::system::errc::not_supported,
                            "Unable to initialize user service, invalid configuration.",
                            ERROR_LOCATION);
      }

      // We require that the server be configured with either SAML or OpenID for user provisioning to work
      // however, we only print a warning here so that we can still run Workbench without SSO configured
      // for automation tests.
      if(!getServerBoolOption(kAuthSaml) && !getServerBoolOption(kAuthOpenId))
      {
         LOG_WARNING_MESSAGE("User provisioning is enabled but Single Sign-On Authentication is not configured.");
      }

      // register the user service process
      LOG_INFO_MESSAGE("Enabling user provisioning");
      tokenStore().addValidToken(nss::kNssToken, "NSS Token", Scope::READ, boost::posix_time::not_a_date_time, false, true);
      registerUserServiceProcess();
      uri_handlers::add(kUserServiceUri, proxyScimRequest);
      session_rpc::addHandler(
          kUserServiceGenerateTokenEndpoint,
          [](const std::string& username,
             boost::shared_ptr<core::http::AsyncConnection> pConnection)
          { generateTokenHandler(pConnection, tokenStore()); },
          false);
      session_rpc::addHandler(
          kUserServiceListTokensEndpoint,
          [](const std::string& username,
             boost::shared_ptr<core::http::AsyncConnection> pConnection)
          { listTokensHandler(pConnection, tokenStore()); },
          false);
      session_rpc::addHandler(
          kUserServiceRevokeTokenEndpoint,
          [](const std::string& username,
             boost::shared_ptr<core::http::AsyncConnection> pConnection)
          { revokeTokenHandler(pConnection, tokenStore()); },
          false);
   }

   return Success();
}

} // namespace user_service
} // namespace server
} // namespace rstudio
