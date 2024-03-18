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
#include <boost/filesystem.hpp>

#include <core/FileUtils.hpp>

#include <core/activation/Activation.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/LocalStreamBlockingClient.hpp>
#include <core/http/ChunkProxy.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/system/Crypto.hpp>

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
#include <server/auth/ServerAuthHandlerOverlay.hpp>

#include <server/session/ServerSessionRpc.hpp>

#include "NssConfig.hpp"
#include "UserServiceProcessOptions.hpp"
#include "UserServiceRpc.hpp"
#include "IAuthTokenStore.hpp"
#include "AuthTokenStore.hpp"
#include "TokenFile.hpp"
#include "ScimClient.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace user_service {

namespace {

static constexpr const char* kWorkbenchNssConfigPath =
    "/etc/rstudio/workbench-nss.conf";
static constexpr const char* kNsswitchConfigPath = "/etc/nsswitch.conf";
static constexpr const char* kUserServiceUri = "/scim/v2";
static constexpr size_t kUserServiceUriLength = strlen(kUserServiceUri);
static constexpr const char* kUserServiceGenerateTokenEndpoint =
    "/user_service/generate_token";
static constexpr const char* kUserServiceListTokensEndpoint =
    "/user_service/list_tokens";
static constexpr const char* kUserServiceRevokeTokenEndpoint =
    "/user_service/revoke_token";
static constexpr const char* kNamedUserLimitEnvVar = "WORKBENCH_NAMED_USER_LIMIT";
static constexpr const char* kUserServiceEnableProfilingEnvVar =
    "USER_SERVICE_ENABLE_PROFILING";
static constexpr const char* kAuthTokenEnvVar = 
    "WORKBENCH_USER_SERVICE_AUTH_TOKEN_PATH";
static  constexpr const char* kStartUidEnvVar = "WORKBENCH_MIN_USER_ID";

static const int minStartUid = 1000;

IAuthTokenStore& tokenStore()
{
   static const auto getConnection = []()
   { return server_core::database::getConnection(); };
   static AuthTokenStore store(getConnection);
   return store;
}

ScimClient& scimClient()
{
   static ScimClient client(
       [](const core::http::Request& request, core::http::Response* pResponse)
       {
          return core::http::sendRequest(
              serverTmpDir().completeChildPath(kUserServiceSocket),
              request,
              pResponse);
       });
   return client;
}

Error registerUserServiceProcess()
{
   const auto databaseOptionsOptional =
       server_core::database::getConnectionOptions();
   if (!databaseOptionsOptional)
   {
      return systemError(
          boost::system::errc::not_supported,
          "Unable to initialize user service, missing database configuration.",
          ERROR_LOCATION);
   }
   const database::ConnectionOptions databaseOptions =
       databaseOptionsOptional.get();
   UserServiceProcessOptions options;
   Error error = options.configure(databaseOptions);
   if (error)
      return error;

   auto namedUserLimit = auth::handler::overlay::getNamedUserLimit();
   auto env = options.environment();
   env.push_back(std::make_pair(kNamedUserLimitEnvVar, std::to_string(namedUserLimit)));

   int startUid = getServerIntOption(kUserProvisioningStartUid, minStartUid);
   env.push_back(std::make_pair(kStartUidEnvVar, std::to_string(startUid)));

   if (getServerBoolOption(kUserServiceProfiling))
   {
      env.push_back({kUserServiceEnableProfilingEnvVar, "1"});
   }

   // register the user service executable with the process monitor
   FilePath userServicePath = getServerPathOption(kUserServicePath);
   processMonitor().registerProcess(
       userServicePath, options.args(), env, false);

   return Success();
}

void proxyScimRequest(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   LOG_DEBUG_MESSAGE("Proxying SCIM request to user service");

   if (!tokenStore().validateRequest(ptrConnection->request()))
   {
      LOG_ERROR_MESSAGE("Invalid token in SCIM request");
      ptrConnection->response().setError(http::status::Unauthorized,
                                         "Invalid token");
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
   { ptrConnection->writeResponse(response); };
   const auto handleError = [](const Error& error) { LOG_ERROR(error); };
   pClient->execute(handleResponse, handleError);
}

bool validateConfig(nss::NssConfig* pNssConfig)
{
   Error error;
   auto valid = true;

   // validate the user service nss config
   const FilePath nssConfigPath(kWorkbenchNssConfigPath);
   if (nssConfigPath.exists())
   {
      std::string nssConfigContents;
      error = readStringFromFile(nssConfigPath, &nssConfigContents);
      if (error)
      {
         LOG_ERROR(error);
         valid = false;
      }

      // Only attempt to validate the config if we didn't already get an error
      if (!error)
      {
         error = nss::validateWorkbenchConfig(nssConfigContents, pNssConfig);
         if (error)
         {
            LOG_ERROR(error);
            valid = false;
         }
      }
   }
   else
   {
      error = writeDefaultConfig(nssConfigPath, pNssConfig);
      if (error)
      {
         error.addProperty("description",
                           "Failed to generate default NSS configuration");
         LOG_ERROR(error);
         valid = false;
      }
      else
      {
         LOG_INFO_MESSAGE("Generated default NSS configuration in " +
                          nssConfigPath.getAbsolutePath());
      }
   }

   // validate the nsswitch config
   const FilePath nsswitchConfigPath(kNsswitchConfigPath);
   std::string nsswitchConfigContents;
   error = readStringFromFile(nsswitchConfigPath, &nsswitchConfigContents);
   if (error)
   {
      LOG_ERROR(error);
      valid = false;
   }

   if (!error)
   {
      error = nss::validateNsswitchConfig(nsswitchConfigContents);
      if (error)
      {
         LOG_ERROR(error);
         valid = false;
      }
   }

   return valid;
}

bool registerAuthTokens(const nss::NssConfig& nssConfig)
{
   bool isValid = true;

   // add external-facing token from environment, if set
   std::string tokenPath = core::system::getenv(kAuthTokenEnvVar);
   if (!tokenPath.empty())
   {
      LOG_INFO_MESSAGE("Reading User Provisioning authentication token from " +
                       tokenPath);

      Error error =
          addToken(tokenPath,
                   boost::filesystem::path(tokenPath).filename().string(),
                   {Permission::WRITE, AccessLevel::USER},
                   tokenStore());

      if (error)
      {
         LOG_ERROR(error);
         isValid = false;
      }
   }

   const auto adminScope = Scope{Permission::READ, AccessLevel::ADMIN};
   // We always attempt to add nss tokens, even if it already exists. The token store
   // will return the existing token value in the error object, which we can then write
   // to the token file. This may be necessary in load balanced environments where
   // a different node may have already generated the token and added it to the database.
   auto tokenResult =
       tokenStore().addValidToken(nss::kNssAdminTokenName,
                                  adminScope,
                                  boost::posix_time::not_a_date_time,
                                  "",
                                  false);

   std::string adminToken;
   if (!tokenResult)
   {
      Error error = tokenResult.error();
      if (error.getCode() != boost::system::errc::file_exists)
      {
         LOG_ERROR(error);
         isValid = false;
      }
      else
         adminToken = error.getProperty("token");
   }
   else
      adminToken = tokenResult.value();

   if (!adminToken.empty())
   {
      writeNewTokenFile(nssConfig.adminTokenPath, adminToken, adminScope, true);
   }

   const auto userScope = Scope{Permission::READ, AccessLevel::USER};
   tokenResult =
       tokenStore().addValidToken(nss::kNssUserTokenName,
                                  userScope,
                                  boost::posix_time::not_a_date_time,
                                  "",
                                  false);

   std::string userToken;
   if (!tokenResult)
   {
      Error error = tokenResult.error();
      if (error.getCode() != boost::system::errc::file_exists)
      {
         LOG_ERROR(error);
         isValid = false;
      }
      else
         userToken = error.getProperty("token");
   }
   else
      userToken = tokenResult.value();

   if (!userToken.empty())
   {
      writeNewTokenFile(nssConfig.userTokenPath, userToken, userScope, true);
   }

   return isValid;
}

void revokeNSSTokens()
{
   tokenStore().revokeToken(nss::kNssAdminTokenName);
   tokenStore().revokeToken(nss::kNssUserTokenName);

   if (!FilePath(kWorkbenchNssConfigPath).exists())
      return;

   // If we have an existing config file but user provisioning has been turned
   // off, make a best-effort attempt to clean up any NSS auth tokens left
   // behind.
   nss::NssConfig config;
   std::string content;
   Error error = readStringFromFile(FilePath(kWorkbenchNssConfigPath), &content);
   if (error)
   {
      error.addProperty("description", "Failed to read NSS configuration");
      LOG_ERROR(error);
      return;
   }

   // Ignore malformed NSS configurations.
   if (nss::validateWorkbenchConfig(content, &config))
      return;

   if (FilePath(config.adminTokenPath).exists())
   {
      error = FilePath(config.adminTokenPath).remove();
      if (error)
      {
         error.addProperty("description",
                           "Failed to remove NSS auth token file");
         LOG_ERROR(error);
      }
      else
      {
         LOG_DEBUG_MESSAGE("Removed stale NSS auth token in " +
                           config.adminTokenPath);
      }
   }

   if (FilePath(config.userTokenPath).exists())
   {
      error = FilePath(config.userTokenPath).remove();
      if (error)
      {
         error.addProperty("description",
                           "Failed to remove NSS auth token file");
         LOG_ERROR(error);
      }
      else
      {
         LOG_DEBUG_MESSAGE("Removed stale NSS auth token in " +
                           config.userTokenPath);
      }
   }
}

} // anonymous namespace

core::Error lockUser(const std::string& username)
{
   return scimClient().lockUser(username);
}

core::Error unlockUser(const std::string& username)
{
   return scimClient().unlockUser(username);
}

Error initialize()
{

   // Always register the user service RPCs, even if the user service is not
   // enabled. This allows admins to set up tokens for the user service before enabling it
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

   // only register the user service if the config enables it and the nss config
   // is valid
   if (getServerBoolOption(kUserProvisioningEnabled))
   {
      nss::NssConfig nssConfig;
      bool isValid = validateConfig(&nssConfig);
      if (!isValid)
      {
         return systemError(
             boost::system::errc::not_supported,
             "Unable to initialize user service, invalid configuration.",
             ERROR_LOCATION);
      }

      isValid = registerAuthTokens(nssConfig);
      if (!isValid)
      {
         return systemError(
             boost::system::errc::not_supported,
             "Unable to initialize user service, problem occurred reading auth tokens.",
             ERROR_LOCATION);
      }

      // register the user service process
      LOG_INFO_MESSAGE("Enabling user provisioning");
      Error error = registerUserServiceProcess();
      if (error)
         return error;

      uri_handlers::add(kUserServiceUri, proxyScimRequest);
   }
   else
   {
      revokeNSSTokens();
   }

   return Success();
}

} // namespace user_service
} // namespace server
} // namespace rstudio
