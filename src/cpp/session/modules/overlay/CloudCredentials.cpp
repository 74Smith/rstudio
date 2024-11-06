/*
 * CloudCredentials.cpp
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

#include <shared_core/FilePath.hpp>

#include <core/FileSerializer.hpp>
#include <core/Log.hpp>
#include <core/system/Environment.hpp>

#include <session/SessionModuleContext.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionServerRpc.hpp>

#include "CloudCredentials.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace cloud_credentials {

// Forward-declare these so we can call them recursively.
void refreshAwsCredentialsAsync();
void refreshSnowflakeCredentialsAsync();

namespace {

Error responseError(const json::Value& errorValue)
{
   if (!errorValue.isObject())
   {
      return Success();
   }

   json::Object err = json::Object(errorValue.getObject());
   int code = err["code"].getInt();
   if (code != json::errc::ExecutionError)
   {
      return systemError(boost::system::errc::protocol_error,
                         "JSON RPC error: " + err["message"].getString(),
                         ERROR_LOCATION);
   }

   // Execution errors have a nested error object.
   json::Object subErr = err["error"].getObject();

   // Probably a database error.
   return systemError(boost::system::errc::protocol_error,
                      "JSON RPC error: " + subErr["message"].getString(),
                      ERROR_LOCATION);
}

void handleAWSCredentialsResult(const FilePath& tokenFile,
                                const json::Value& rpcResult)
{
   json::JsonRpcResponse response;
   if (!json::JsonRpcResponse::parse(rpcResult, &response))
   {
      LOG_ERROR_MESSAGE("Malformed JSON RPC response.");
      return;
   }

   // Use the existing RPC debugging mechanism.
   if (!system::getenv("RSTUDIO_SESSION_RPC_DEBUG").empty())
   {
      std::cout << "<<<" << std::endl;
      response.getRawResponse().writeFormatted(std::cout);
      std::cout << std::endl;
   }

   Error error = responseError(response.error());
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (!response.result().getBool())
   {
      // No ID token for this user.
      return;
   }

   std::string token;
   error = response.getField("token", &token);
   if (error)
   {
      error.addProperty("description", "Malformed JSON RPC response.");
      LOG_ERROR(error);
      return;
   }

   error = writeStringToFile(tokenFile, token);
   if (error)
   {
      // Probably a unfixable filesystem error. Don't bother trying to refresh.
      LOG_ERROR(error);
      return;
   }

   // Opportunistically try to make the token file 0600. Tokens can end up in
   // /tmp if PAM sessions are disabled, so we want to try and lock them down if
   // we can.
   error = tokenFile.changeFileMode(FileMode::USER_READ_WRITE);
   if (error)
   {
      error.addProperty("path", tokenFile.getAbsolutePath());
      error.addProperty("description", "Failed to change token file mode");
      LOG_ERROR(error);
   }

   // Tokens expire, so we need to refresh them periodically.
   //
   // TODO: Use the actual token expiry timestamp to schedule this more
   // intelligently.
   module_context::scheduleDelayedWork(boost::posix_time::minutes(5),
                                       refreshAwsCredentialsAsync);
}

void handleSnowflakeCredentialsResult(const FilePath& configFile,
                                      const std::string& account,
                                      const json::Value& rpcResult)
{
   json::JsonRpcResponse response;
   if (!json::JsonRpcResponse::parse(rpcResult, &response))
   {
      LOG_ERROR_MESSAGE("Malformed JSON RPC response.");
      return;
   }

   // Use the existing RPC debugging mechanism.
   if (!system::getenv("RSTUDIO_SESSION_RPC_DEBUG").empty())
   {
      std::cout << "<<<" << std::endl;
      response.getRawResponse().writeFormatted(std::cout);
      std::cout << std::endl;
   }

   Error error = responseError(response.error());
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (!response.result().getBool())
   {
      // No Snowflake access token for this user.
      return;
   }

   std::string token;
   error = response.getField("access_token", &token);
   if (error)
   {
      error.addProperty("description", "Malformed JSON RPC response");
      LOG_ERROR(error);
      return;
   }

   // Write a Snowflake configuration file of the form
   //
   // [workbench]
   // account = "account-id"
   // token = "token"
   // authenticator = "oauth"
   const std::string config = "# This file was automatically generated by "
     "Posit Workbench. Do not edit.\n[workbench]\naccount = \"" + account +
      "\"\ntoken = \"" + token + "\"\nauthenticator = \"oauth\"\n";

   error = writeStringToFile(configFile, config);
   if (error)
   {
      // Probably a unfixable filesystem error. Don't bother trying to refresh.
      LOG_ERROR(error);
      return;
   }

   // Opportunistically try to make the token file 0600.
   error = configFile.changeFileMode(FileMode::USER_READ_WRITE);
   if (error)
   {
      error.addProperty("path", configFile.getAbsolutePath());
      error.addProperty("description",
                        "Failed to change Snowflake config file mode");
      LOG_ERROR(error);
   }

   // Tokens expire, so we need to refresh them periodically.
   //
   // TODO: Use the actual token expiry timestamp to schedule this more
   // intelligently.
   module_context::scheduleDelayedWork(boost::posix_time::minutes(5),
                                       refreshSnowflakeCredentialsAsync);
}

FilePath s_awsTokenFile;
std::string s_awsRoleArn;

std::string s_snowflakeAccount;
std::string s_snowflakeRole;
FilePath s_snowflakeConnectionsFile;

void onSessionInfo(json::Object* pSessionInfo)
{
   // These are blank if there are no Workbench-managed credentials.
   (*pSessionInfo)["aws_role_arn"] = s_awsRoleArn;
   (*pSessionInfo)["aws_role_session_name"] = system::getenv("AWS_ROLE_SESSION_NAME");
   (*pSessionInfo)["snowflake_role"] = s_snowflakeRole;
   (*pSessionInfo)["snowflake_account"] = s_snowflakeAccount;
   (*pSessionInfo)["job_supervisor_enabled"] =
      session::options().getBoolOverlayOption(kManagedCredentialsInJobsEnabled);
}

constexpr const char* snowflakeConfig = R"(# This file was automatically generated by Posit Workbench. Do not edit.
default_connection_name = "workbench"
)";

/**
 * This function constructs the expected scope for a role by stripping any
 * enclosing double quotes from the given role identifier.
 * 
 * Snowflake allows role identifiers to be enclosed in double quotes, but the
 * quotes are not present in the token scope returned by the OAuth token
 * endpoint. As this becomes the value stored by Workbench, when searching for a
 * token we construct the expected scope as such (without any enclosing quotes).
 */
std::string expectedScopeForSnowflakeRole(const std::string snowflakeRole)
{
   std::string role = snowflakeRole;
   if (boost::algorithm::starts_with(role, "\"") &&
       boost::algorithm::ends_with(role, "\""))
   {
      role = role.substr(1, role.size() - 2);
   }

   return "refresh_token session:role:" + role;
}

} // anonymous namespace

void refreshAwsCredentialsAsync()
{
   if (s_awsTokenFile.isEmpty())
   {
      return;
   }

   std::string method("/id_token");
   json::JsonRpcRequest request;
   request.method = method;

   server_rpc::invokeServerRpcAsync(
      method, request.toJsonObject(),
      [=](const json::Value& rpcResult)
      {
         handleAWSCredentialsResult(s_awsTokenFile, rpcResult);
      },
      [](const Error& e)
      {
         // Note: this handler is for errors in the RPC layer, not error RPC
         // responses. Not much we can do but log.
         Error error = e;
         error.addProperty("description",
                           "Failed to retrieve Workbench-managed AWS "
                           "credentials, which may prevent authentication from "
                           "working. Check that launcher-sessions-callback-address "
                           "is configured correctly");
         LOG_ERROR(error);
      });
}

void refreshSnowflakeCredentialsAsync()
{
   if (s_snowflakeAccount.empty() || s_snowflakeRole.empty())
   {
      LOG_DEBUG_MESSAGE("Can't refresh Snowflake credentials with an empty "
                        "SNOWFLAKE_ACCOUNT or SNOWFLAKE_ROLE");
      return;
   }

   const std::string method("/oauth_token");
   json::Array params;
   params.push_back(
      "https://" + s_snowflakeAccount + ".snowflakecomputing.com/oauth");
   params.push_back(expectedScopeForSnowflakeRole(s_snowflakeRole));
   json::JsonRpcRequest request;
   request.method = method;
   request.params = params;

   server_rpc::invokeServerRpcAsync(
      method, request.toJsonObject(),
      [=](const json::Value& rpcResult)
      {
         handleSnowflakeCredentialsResult(s_snowflakeConnectionsFile,
                                          s_snowflakeAccount,
                                          rpcResult);
      },
      [](const Error& e)
      {
         // Note: this handler is for errors in the RPC layer, not error RPC
         // responses. Not much we can do but log.
         Error error = e;
         error.addProperty("description",
                           "Failed to retrieve Workbench-managed Snowflake "
                           "credentials, which may prevent authentication from "
                           "working. Check that launcher-sessions-callback-address "
                           "is configured correctly");
         LOG_ERROR(error);
      });
}

Error initialize()
{
   // Workbench-managed credentials are feature-gated by license tier, but
   // gating occurs in the server during launch so we don't make any additional
   // checks here.

   module_context::events().onSessionInfo.connect(onSessionInfo);

   Error error = module_context::sourceModuleRFile("CloudCredentials.R");
   if (error)
   {
      return error;
   }

   // Check for Workbench-managed AWS credentials.
   //
   // Note that we can't just check if AWS_WEB_IDENTITY_TOKEN_FILE is set,
   // because environment variables persist when sessions are suspended and
   // might have been supplied by the user or by something like IAM Roles for
   // Service Accounts on EKS. So we explicitly check for a path we know we own.
   const std::string awsTokenEnv = system::getenv("AWS_WEB_IDENTITY_TOKEN_FILE");
   if (awsTokenEnv.find("posit-workbench") != std::string::npos)
   {
      s_awsTokenFile = FilePath(awsTokenEnv);
      s_awsRoleArn = system::getenv("AWS_ROLE_ARN");

      error = s_awsTokenFile.getParent().ensureDirectory();
      if (error)
      {
         return error;
      }

      LOG_INFO_MESSAGE("Attempting to write a token for AWS credentials into " +
                       s_awsTokenFile.getAbsolutePath());

      // We don't need to stall session startup for this, because the worst that
      // can happen is that AWS_WEB_IDENTITY_TOKEN_FILE is absent for a brief
      // window when the session starts.
      refreshAwsCredentialsAsync();
   }
   else if (!awsTokenEnv.empty())
   {
      LOG_INFO_MESSAGE("Detected existing AWS credentials in " + awsTokenEnv +
                       ", skipping");
   }

   // Check for Workbench-managed Snowflake credentials.
   const std::string snowflakeEnv = system::getenv("SNOWFLAKE_HOME");
   if (snowflakeEnv.find("posit-workbench") != std::string::npos)
   {
      s_snowflakeAccount = system::getenv("SNOWFLAKE_ACCOUNT");
      s_snowflakeRole = system::getenv("SNOWFLAKE_ROLE");
      s_snowflakeConnectionsFile = FilePath(snowflakeEnv)
         .completePath("connections.toml");

      error = s_snowflakeConnectionsFile.getParent().ensureDirectory();
      if (error)
      {
         return error;
      }

      // Generate the static Snowflake config.toml file immediately.
      const FilePath snowflakeConfigFile = FilePath(snowflakeEnv)
         .completePath("config.toml");
      error = writeStringToFile(snowflakeConfigFile, snowflakeConfig);
      if (error)
      {
         error.addProperty("description",
                           "Failed to write Workbench-managed Snowflake configuration");
         return error;
      }
      error = snowflakeConfigFile.changeFileMode(FileMode::USER_READ_WRITE);
      if (error)
      {
         error.addProperty("path", snowflakeConfigFile.getAbsolutePath());
         error.addProperty("description",
                           "Failed to change Snowflake config file mode");
         return error;
      }

      LOG_INFO_MESSAGE("Attempting to write Snowflake configuration into " +
                       s_snowflakeConnectionsFile.getAbsolutePath());

      refreshSnowflakeCredentialsAsync();
   }
   else if (!snowflakeEnv.empty())
   {
      LOG_INFO_MESSAGE("Detected existing Snowflake configuration in " +
                       snowflakeEnv + ", skipping");
   }

   return Success();
}

} // namespace cloud_credentials
} // namespace modules
} // namespace session
} // namespace rstudio
