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

#include <server/auth/api/IAuthTokenStore.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

#include <server/auth/api/TokenFile.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;
using namespace rstudio::server::auth::api;

namespace rstudio {
namespace server {
namespace user_service {

namespace {

static constexpr const char* kWorkbenchNssConfigPath =
    "/etc/rstudio/workbench-nss.conf";
static constexpr const char* kNsswitchConfigPath = "/etc/nsswitch.conf";
static constexpr const char* kUserServiceUri = "/scim/v2";
static constexpr const char* kAuthTokenEnvVar = 
    "WORKBENCH_USER_SERVICE_AUTH_TOKEN_PATH";

PidType s_lastPid = 0; 

Result<std::string> ensureNssToken(const std::string& tokenName,
                                   const Scope& scope)
{
   // We always attempt to add nss tokens, even if it already exists. The token store
   // will return the existing token value in the error object, which we can then write
   // to the token file. This may be necessary in load balanced environments where
   // a different node may have already generated the token and added it to the database.
   auto tokenResult = tokenStore().addValidToken(tokenName,
                                                scope,
                                                boost::posix_time::not_a_date_time,
                                                "",
                                                false);

   if (!tokenResult)
   {
      Error error = tokenResult.error();
      if (error.getCode() != boost::system::errc::file_exists)
         return Unexpected(error);
      return error.getProperty("token");
   }

   return tokenResult.value();
}

Result<std::string> nssAdminToken()
{
   static const auto tokenResult = ensureNssToken(nss::kNssAdminTokenName,
                                                 {Permission::READ, AccessLevel::ADMIN});
   return tokenResult;
}

Result<std::string> nssUserToken()
{
   static const auto tokenResult = ensureNssToken(nss::kNssUserTokenName,
                                                 {Permission::READ, AccessLevel::USER});
   return tokenResult;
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
   const auto error =
       options.configure(databaseOptions, nssUserToken(), nssAdminToken());
   if (error)
      return error;

   auto userServiceProcessOps = boost::function<bool(core::system::ProcessOperations&)>();

   if (!options.postgresPassword().empty())
   {
      const auto stdin = options.postgresPassword() + '\n';
      userServiceProcessOps =
          [stdin](core::system::ProcessOperations& process)
      {
         if (s_lastPid == process.getPid())
            return true;

         LOG_DEBUG_MESSAGE(
             "Sending database password to user service with pid: " +
             std::to_string(process.getPid()) +
             " s_lastPid: " + std::to_string(s_lastPid));

         Error error = process.writeToStdin(stdin, true);

         if (error)
         {
            LOG_DEBUG_MESSAGE(
                "Error sending database password to user service with pid: " +
                std::to_string(process.getPid()));
            LOG_ERROR(error);
            return false;
         }
         s_lastPid = process.getPid();
         return true;
      };
   }

   // register the user service executable with the process monitor
   FilePath userServicePath = getServerPathOption(kUserServicePath);
   processMonitor().registerProcess(
       userServicePath, options.args(), options.environment(), false, userServiceProcessOps);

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
           ptrConnection->ioContext(),
           serverTmpDir().completeChildPath(kUserServiceSocket)));

   http::Request userServiceRequest;
   userServiceRequest.assign(ptrConnection->request());
   // replace the Authorization header with the trusted internal request key
   const auto requestKeyResult = userServiceRequestKey();
   if (requestKeyResult)
   {
      userServiceRequest.replaceHeader("Authorization", "Bearer " + requestKeyResult.value());
   }
   else
   {
      LOG_ERROR(requestKeyResult.error());
      ptrConnection->response().setError(http::status::InternalServerError,
                                         "Failed to obtain internal request key");
      ptrConnection->writeResponse();
      return;
   }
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
   const auto adminTokenResult = nssAdminToken();

   if (adminTokenResult)
   {
      writeNewTokenFile(nssConfig.adminTokenPath, adminTokenResult.value(), adminScope, true);
   }
   else
   {
      LOG_ERROR(adminTokenResult.error());
      isValid = false;
   }

   const auto userScope = Scope{Permission::READ, AccessLevel::USER};
   const auto userTokenResult = nssUserToken();
   if (userTokenResult)
   {
      writeNewTokenFile(nssConfig.userTokenPath, userTokenResult.value(), userScope, true);
   }
   else
   {
      LOG_ERROR(userTokenResult.error());
      isValid = false;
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

const ScimClient& userServiceClient()
{
   AttributeOptions openIdOptions = {
       .emailAttribute = getServerStringOption(kAuthOpenIdEmailClaim),
       .nameAttribute = getServerStringOption(kAuthOpenIdNameClaim),
       .posixIdAttribute = getServerStringOption(kAuthOpenIdPosixIdClaim),
       .posixNameAttribute = getServerStringOption(kAuthOpenIdPosixNameClaim),
       .homeDirectoryAttribute = getServerStringOption(kAuthOpenIdHomeDirClaim),
       .groupsAttribute = getServerStringOption(kAuthOpenIdGroupsClaim)};
   AttributeOptions samlOptions = {
       .emailAttribute = getServerStringOption(kAuthSamlSpAttributeEmail),
       .nameAttribute = getServerStringOption(kAuthSamlSpAttributeName),
       .posixIdAttribute = getServerStringOption(kAuthSamlSpAttributePosixId),
       .posixNameAttribute = getServerStringOption(kAuthSamlSpAttributePosixName),
       .homeDirectoryAttribute = getServerStringOption(kAuthSamlSpAttributeHomeDir),
       .groupsAttribute = getServerStringOption(kAuthSamlSpAttributeGroups)};
   static ScimClient client(
       [](core::http::Request& request, core::http::Response* pResponse)
       {
         // Add the internal request key to the request
         const auto requestKeyResult = userServiceRequestKey();
         if (requestKeyResult)
         {
            request.addHeader("Authorization", "Bearer " + requestKeyResult.value());
         }
          return core::http::sendRequest(
              serverTmpDir().completeChildPath(kUserServiceSocket),
              request,
              pResponse);
       },
       openIdOptions,
       samlOptions);
   return client;
}

Error initialize()
{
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
