/*
 * UserServiceRpc.cpp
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

#include "UserServiceRpc.hpp"

#include <shared_core/DateTime.hpp>

#include <core/Log.hpp>
#include <core/json/JsonRpc.hpp>

#include "AuthTokenStore.hpp"
#include "NssConfig.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {

namespace {

struct GenerateTokenParams
{
   std::string name;
   Scope scope;
   int durationInDays;
   bool force;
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

   return GenerateTokenParams{tokenName, scope, durationInDays, force};
}

boost::optional<std::string> validateRevokeTokenParams(
    const json::Array& params,
    boost::shared_ptr<core::http::AsyncConnection> pConnection)
{
   if (params.getSize() == 0)
   {
      // indicates that we should revoke all non-ephemeral tokens
      return std::string();
   }

   json::Value requestValue = params.getValueAt(0);
   if (!requestValue.isObject())
   {
      return boost::none;
   }

   json::Object requestObject = requestValue.getObject();

   if (!requestObject.hasMember("name"))
   {
      return boost::none;
   }

   json::Value tokenValue = requestObject["name"];
   if (!tokenValue.isString())
   {
      return boost::none;
   }
   return tokenValue.getString();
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
      if (name != nss::kNssAdminTokenName && name != nss::kNssUserTokenName)
         tokens.push_back(tokenPair.second);
   }
   return tokens;
}

} // anonymous namespace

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
   const auto tokenResult = tokenStore.addValidToken(params.name, params.scope, expiry);
   if (!tokenResult)
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Unable to add authentication token for the user service.",
                          tokenResult.error(),
                          ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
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
   std::vector<Token> tokens = getFilteredTokens(tokenStore);
   std::sort(tokens.begin(), tokens.end(), [](const Token& lhs, const Token& rhs)
   {
      return lhs.created < rhs.created;
   });

   json::JsonRpcResponse response;
   json::Array tokenArray;
   for(const auto& token : tokens)
   {
      json::Object tokenObject;
      tokenObject["name"] = token.name;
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

   const auto paramsOptional = validateRevokeTokenParams(request.params, pConnection);
   if (!paramsOptional)
   {
      Error error =
          core::Error(boost::system::errc::invalid_argument,
                      "Invalid request. Params should either be an empty array "
                      "to revoke all tokens, or an array with a single object "
                      "with a name field indicating the token to revoke.",
                      ERROR_LOCATION);
      writeErrorResponse(pConnection, error);
      return;
   }

   std::string tokenName = paramsOptional.get();

   if (!tokenName.empty())
   {
      auto tok = std::find_if(tokens.begin(),
                              tokens.end(),
                              [&tokenName](const Token& token)
                              { return token.name == tokenName; });

      if (tok != tokens.end())
      {
         if (!tok->isEphemeral)
            tokensToRevoke.push_back(tokenName);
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
      for (const auto& token : tokens)
      {
         if (!token.isEphemeral)
            tokensToRevoke.push_back(token.name);
      }
   }

   json::JsonRpcResponse response;
   json::Array revokedTokens;

   for(const auto& tokenName : tokensToRevoke)
   {
      if (tokenStore.revokeToken(tokenName))
      {
         revokedTokens.push_back(tokenName);
      }
   }

   response.setResult(true);
   if(!revokedTokens.isEmpty())
   {
      response.setField("revoked", revokedTokens);
   }

   json::setJsonRpcResponse(response, &(pConnection->response()));
   pConnection->writeResponse();
}

} // namespace user_service
} // namespace server
} // namespace rstudio
