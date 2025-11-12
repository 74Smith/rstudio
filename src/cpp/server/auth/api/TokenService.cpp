/*
 * TokenService.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

#include "TokenServiceRpc.hpp"

#include <shared_core/DateTime.hpp>

#include <core/Database.hpp>
#include <server_core/ServerDatabase.hpp>
#include <core/Log.hpp>
#include <core/json/JsonRpc.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include <server/auth/api/IAuthTokenStore.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

#include <server/auth/api/TokenFile.hpp>
#include <server/gatekeeper/FeatureGating.hpp>

#include "../../user_service/NssConfig.hpp"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace auth {
namespace api {

namespace {

struct GenerateTokenParams
{
   std::string name;
   Scope scope;
   int durationInDays;
   bool force;
   ApiTokenType apiTokenType;
   std::string username;
   std::string tokenHash; 
   std::string token;
};

void writeErrorResponse(
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    const Error& error)
{
   LOG_ERROR(error);
   json::JsonRpcResponse response;
   response.setError(error);
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

boost::optional<GenerateTokenParams> validateGenerateTokenParams(
    const json::Array& params,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{

   if (params.getSize() != 1)
   {
      return boost::none;
   }

   json::Value requestValue = params.getValueAt(0);
   if (!requestValue.isObject())
   {
      return boost::none;
   }

   json::Object requestObject = requestValue.getObject();

   if (!requestObject.hasMember("name") || !requestObject.hasMember("permission") || 
       !requestObject.hasMember("access_level") || !requestObject.hasMember("duration") ||
       (requestObject.hasMember("force") && !requestObject["force"].isBool()))
   {
      return boost::none;
   }

   json::Value tokenValue = requestObject["name"];
   if (!tokenValue.isString())
   {
      return boost::none;
   }
   std::string tokenName = tokenValue.getString();

   json::Value permissionValue = requestObject["permission"];
   if (!permissionValue.isString())
   {
      return boost::none;
   }
   std::string permissionString = permissionValue.getString();

   json::Value accessLevelValue = requestObject["access_level"];
   if (!accessLevelValue.isString())
   {
      return boost::none;
   }
   std::string accessLevelString = accessLevelValue.getString();
   
   json::Value durationValue = requestObject["duration"];
   if (!durationValue.isInt())
   {
      return boost::none;
   }
   int durationInDays = durationValue.getInt();

   Scope scope;
   if (permissionString == "WRITE")
      scope.permission = Permission::WRITE;
   else if (permissionString == "READ")
      scope.permission = Permission::READ;
   else
   {
      return boost::none;
   }

   if (accessLevelString == "USER")
      scope.accessLevel = AccessLevel::USER;
   else if (accessLevelString == "ADMIN")
      scope.accessLevel = AccessLevel::ADMIN;
   else
   {
      return boost::none;
   }

   // Tokens are not forced by default
   bool force = false;
   if (requestObject.hasMember("force"))
   {
      force = requestObject["force"].getBool();
   }

   ApiTokenType apiTokenType = ApiTokenType::USER_SERVICE;
   if (requestObject.hasMember("apiTokenType"))
   {
      json::Value typeValue = requestObject["apiTokenType"];
      if (!typeValue.isString())
         return boost::none;

      std::string apiTokenStr = typeValue.getString();
      if (!getTokenTypeFromName(apiTokenStr, &apiTokenType))
         return boost::none;
   }
   std::string username;
   if (requestObject.hasMember("username"))
   {
      json::Value usernameVal = requestObject["username"];
      if (!usernameVal.isString())
         return boost::none;
      username = usernameVal.getString();
   }

   std::string tokenHash;
   if (requestObject.hasMember("tokenHash"))
   {
      json::Value tokenHashVal = requestObject["tokenHash"];
      if (!tokenHashVal.isString())
         return boost::none;
      tokenHash = tokenHashVal.getString();
   }

   std::string token;
   if (requestObject.hasMember("token"))
   {
      json::Value tokenVal = requestObject["token"];
      if (!tokenVal.isString())
         return boost::none;
      token = tokenVal.getString();
   }

   if (!tokenHash.empty() && !token.empty())
      return boost::none;

   return GenerateTokenParams{tokenName, scope, durationInDays, force, apiTokenType, username, tokenHash, token};
}

bool validateRevokeTokenParams(
    const json::Array& params,
    boost::shared_ptr<core::http::AsyncConnection> pConnection,
    std::string* pName,
    std::string* pType)
{
   *pName = std::string();
   *pType = std::string();
   json::Value requestValue;
   if (params.getSize() == 0 || !(requestValue = params.getValueAt(0)).isObject())
      return true; // remove all

   json::Object requestObject = requestValue.getObject();

   bool hasName = requestObject.hasMember("name");
   bool hasType = requestObject.hasMember("type");
   if (!hasName && !hasType)
      return false; // Invalid parameters object

   if (hasName)
   {
      json::Value tokenValue = requestObject["name"];
      if (!tokenValue.isString())
         return false;
      *pName = tokenValue.getString();
   }
   if (hasType)
   {
      json::Value tokenValue = requestObject["type"];
      if (!tokenValue.isString())
         return false;
      *pType = tokenValue.getString();
   }
   return true;
}

/**
 * @brief Filters internal tokens out of the token store
 *
 * Workbench generates tokens for the NSS library which we do not
 * want to display in the token list. This function filters out
 * those tokens.
 *
 * @param tokenStore The token store to filter
 * @return std::vector<Token> The filtered list of tokens.
 */
std::vector<Token> getFilteredTokens(IAuthTokenStore& tokenStore)
{
   std::vector<Token> tokens;
   for (const auto& tokenPair : tokenStore.getTokens())
   {
      const auto& name = tokenPair.second.name;
      const auto& type = tokenPair.second.apiTokenType;
      if (name != user_service::nss::kNssAdminTokenName && 
          name != user_service::nss::kNssUserTokenName && 
          type != ApiTokenType::SESSION_REFRESH)
         tokens.push_back(tokenPair.second);
   }
   return tokens;
}

} // anonymous namespace


IAuthTokenStore& tokenStore()
{
   static const auto getConnection = []()
   { return server_core::database::getConnection(); };
   static AuthTokenStore store(getConnection);
   return store;
}

Error initialize()
{
   session_rpc::addHandler(
         kAuthApiGenerateTokenEndpoint,
         [](const std::string& username,
            boost::shared_ptr<core::http::AsyncConnection> pConnection)
         { generateTokenHandler(pConnection, tokenStore()); },
         false);
   session_rpc::addHandler(
         kAuthApiListTokensEndpoint,
         [](const std::string& username,
            boost::shared_ptr<core::http::AsyncConnection> pConnection)
         { listTokensHandler(pConnection, tokenStore()); },
         false);
   session_rpc::addHandler(
         kAuthApiRevokeTokenEndpoint,
         [](const std::string& username,
            boost::shared_ptr<core::http::AsyncConnection> pConnection)
         { revokeTokenHandler(pConnection, tokenStore()); },
         false);

   return Success();
}

void generateTokenHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection, IAuthTokenStore& tokenStore)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   const auto paramsOptional = validateGenerateTokenParams(request.params, pConnection);
   if (!paramsOptional)
   {
      Error error =
          core::Error(boost::system::errc::invalid_argument,
                      "Invalid request. Params should contain an Object value "
                      "with fields name, scope, and duration.",
                      ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }
   const auto params = paramsOptional.get();

   // user api tokens are used for the workbench public API - which requires a license check
   if (params.apiTokenType == ApiTokenType::USER_API)
   {
      Error error;
      if (!gatekeeper::isFeatureAllowed(core::gatekeeper::WorkbenchApi, &error))
      {
         LOG_WARNING_MESSAGE("USER_API token provisioning denied: " + error.getProperty("description"));
         error.addOrUpdateProperty("description", "USER_API token provisioning requires Enhanced or Advanced license tier");
         writeErrorResponse(pConnection, error);
         return;
      }
   }

   if (params.force)
   {
      // This is a noop if the token doesn't exist
      tokenStore.revokeToken(params.name);
   }

   boost::posix_time::ptime expiry;
   if (params.durationInDays == -1)
   {
      expiry = boost::posix_time::not_a_date_time;
   }
   else
   {
      const auto now = boost::posix_time::second_clock::universal_time();
      expiry = now + boost::posix_time::hours(params.durationInDays * 24);
   }

   std::string tokenStr;
   // Nss tokens, and pre-hashed use false here
   bool shouldHash = true;

   if (!params.tokenHash.empty())
   {
      tokenStr = params.tokenHash;
      shouldHash = false;
   }
   else if (!params.token.empty())
   {
      tokenStr = params.token;
   }
   
   const auto tokenResult = tokenStore.addValidToken(params.name, params.scope, expiry,
                                                     tokenStr, shouldHash,
                                                     false /* not ephemeral */, std::string() /* path */,
                                                     params.apiTokenType, params.username);
   if (!tokenResult)
   {
      //error = systemError(boost::system::errc::protocol_error,
      //                    "Unable to add authentication token",
      //                    tokenResult.error(),
      //                    ERROR_LOCATION);
      writeErrorResponse(pConnection, tokenResult.error());
      return;
   }
   const auto token = tokenResult.value();

   LOG_INFO_MESSAGE("Generated token for user service with name: " + params.name);

   json::JsonRpcResponse response;
   response.setResult(true);
   response.setField("token", token);
   json::setJsonRpcResponse(response, &(pConnection->response()));

   pConnection->writeResponse();
}

void listTokensHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection, IAuthTokenStore& tokenStore)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      writeErrorResponse(pConnection, error);
      return;
   }

   bool filterTokensByType = false;
   ApiTokenType filterType;
   if (request.params.getSize() > 0)
   {
      json::Value requestValue;
      if (request.params.getSize() != 1 || !(requestValue = request.params.getValueAt(0)).isObject())
      {
         Error error =
             core::Error(boost::system::errc::invalid_argument,
                         "Invalid request. Params should contain an Object value "
                         "with an option type field.",
                         ERROR_LOCATION);
         writeErrorResponse(pConnection, error);
         return;
      }
      json::Object requestObject = requestValue.getObject();
      if (requestObject.hasMember("type"))
      {
         json::Value tokenValue = requestObject["type"];
         if (tokenValue.isString())
         {
            filterTokensByType = true;
            if (!getTokenTypeFromName(tokenValue.getString(), &filterType))
            {
               Error error =
                   core::Error(boost::system::errc::invalid_argument,
                         "Invalid api token type", ERROR_LOCATION);
               writeErrorResponse(pConnection, error);
               return;
            }
         }
      }
   }

   std::vector<Token> tokens = getFilteredTokens(tokenStore);
   std::sort(tokens.begin(), tokens.end(), [](const Token& lhs, const Token& rhs)
   {
      return lhs.created < rhs.created;
   });

   json::JsonRpcResponse response;
   json::Array tokenArray;
   for(const auto& token : tokens)
   {
      if (filterTokensByType && token.apiTokenType != filterType)
         continue;
      json::Object tokenObject;
      tokenObject["name"] = token.name;
      tokenObject["apiTokenType"] = getNameFromTokenType(token.apiTokenType);
      tokenObject["username"] = token.username;
      tokenObject["token"] = token.identity + "****************************";
      tokenObject["created"] = date_time::format(token.created, date_time::kIso8601Format);
      tokenObject["expires"] = date_time::format(token.expiry, date_time::kIso8601Format);
      tokenObject["last_used"] = date_time::format(token.lastUsed, date_time::kIso8601Format);
      tokenObject["permission"] = token.scope.permission == Permission::READ ? "READ" : "WRITE";
      tokenObject["access_level"] = token.scope.accessLevel == AccessLevel::USER ? "USER" : "ADMIN";
      tokenObject["path"] = token.filePath;
      tokenArray.push_back(tokenObject);
   }
   response.setResult(true);
   if(!tokenArray.isEmpty())
   {
      response.setField("tokens", tokenArray);
   }
   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();

}

void revokeTokenHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection, IAuthTokenStore& tokenStore)
{
   json::JsonRpcRequest request;
   Error error = json::parseJsonRpcRequest(pConnection->request().body(), &request);
   if (error)
   {
      LOG_ERROR(error);
      json::setJsonRpcError(error, &pConnection->response());
      pConnection->writeResponse();
      return;
   }
   
   std::vector<std::string> tokensToRevoke;
   std::vector<Token> tokens = getFilteredTokens(tokenStore);

   std::string nameToRevoke, typeToRevokeName;
   if (!validateRevokeTokenParams(request.params, pConnection, &nameToRevoke, &typeToRevokeName))
   {
      LOG_ERROR_MESSAGE("revokeToken parameters invalid");
      Error error =
          core::Error(boost::system::errc::invalid_argument,
                      "Invalid request. Expecting either no parameters to revoke all tokens, or one parameter with name and type.",
                      ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   if (!nameToRevoke.empty())
   {
      auto tok = std::find_if(tokens.begin(),
                              tokens.end(),
                              [&nameToRevoke](const Token& token)
                              { return token.name == nameToRevoke; });

      if (tok != tokens.end())
      {
         if (!tok->isEphemeral)
            tokensToRevoke.push_back(nameToRevoke);
         else
         {
            Error error = core::Error(boost::system::errc::invalid_argument,
                                      "Unable to revoke token. Token file " +
                                          tok->filePath +
                                          " should be removed instead.",
                                      ERROR_LOCATION);
            LOG_ERROR(error);
            writeErrorResponse(pConnection, error);
            return;
         }
      }
   }
   else
   {
      ApiTokenType typeToRevoke;
      bool filterByType = !typeToRevokeName.empty();
      if (filterByType && !getTokenTypeFromName(typeToRevokeName, &typeToRevoke))
      {
         Error error =
             core::Error(boost::system::errc::invalid_argument,
                         "Invalid request. API token type unrecognized: " + typeToRevokeName, ERROR_LOCATION);
         writeErrorResponse(pConnection, error);
         return;
      }

      if (!filterByType)
         LOG_DEBUG_MESSAGE("Revoking all tokens");
      else
         LOG_DEBUG_MESSAGE("Revoking all tokens of type: " + typeToRevokeName);
         
      for (const auto& token : tokens)
      {
         if (!token.isEphemeral && (!filterByType || typeToRevoke == token.apiTokenType))
            tokensToRevoke.push_back(token.name);
      }
   }

   json::JsonRpcResponse response;
   json::Array revokedTokens;
   json::Array failedTokens;

   for(const auto& tokenToRevoke : tokensToRevoke)
   {
      if (tokenStore.revokeToken(tokenToRevoke))
      {
         revokedTokens.push_back(tokenToRevoke);
      }
      else
      {
         failedTokens.push_back(nameToRevoke);
      }
   }

   response.setResult(true);
   if(!revokedTokens.isEmpty())
   {
      response.setField("revoked", revokedTokens);
   }
   if(!failedTokens.isEmpty())
   {
      response.setField("failed", failedTokens);
   }

   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio
