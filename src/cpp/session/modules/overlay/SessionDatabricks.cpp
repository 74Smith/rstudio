/*
 * SessionDatabricks.cpp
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

#include "SessionDatabricks.hpp"
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/SessionServerRpc.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>

#include <core/Exec.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/JsonRpc.hpp>

#include <r/RExec.hpp>
#include <r/RSexp.hpp>
#include <r/RJson.hpp>

#include "session-config.h"

using namespace rstudio::core;
namespace rstudio {
namespace session {
namespace modules {
namespace databricks {

bool s_databricksEnabled = false;

void onSessionInfo(json::Object* pSessionInfo)
{
   json::Object& sessionInfo = *pSessionInfo;
   sessionInfo["databricks_enabled"] = s_databricksEnabled;
}

core::Error databricksGetRpc(const core::json::JsonRpcRequest& request, core::json::JsonRpcResponse* pResponse)
{
   core::json::Object jsonResult;
   std::string apiPath, apiType, params;
   core::Error error = core::json::readParams(
            request.params,
            &apiPath,
            &apiType,
            &params
   );
   if (error)
   {
      return error;
   }

   // Identify to Databricks that requests are coming from Workbench.
   // Set the user agent env var if it is not already set.
   if (system::getenv("SPARK_CONNECT_USER_AGENT").empty())
   {
      system::setenv("SPARK_CONNECT_USER_AGENT", "posit-workbench-rstudio/" RSTUDIO_VERSION);
   }

   SEXP result;
   r::sexp::Protect protect;
   error = r::exec::RFunction(".rs.performDatabricksRequest")
            .addParam(apiPath)
            .addParam(apiType)
            .addParam(params)
            .call(&result, &protect);
   std::string databricksResult = r::sexp::asString(result);
   LOG_DEBUG_MESSAGE(databricksResult);
   jsonResult["response"] = databricksResult;
   pResponse->setResult(jsonResult);
   return core::Success();
}

bool databricksEnabled()
{
   return s_databricksEnabled;
}

// Forward-declare this so it can be called recursively.
void refreshCredentialsAsync();

std::string s_databricksHost;
FilePath s_databricksConfigFile;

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

void handleOAuthTokenRpcResult(const FilePath& configFile,
                               const std::string& host,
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
      // No Databricks access token for this user.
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

   // Write a Databricks configuration file of the form
   //
   // [workbench]
   // host = https://example.cloud.databricks.com
   // token = <access_token>
   const std::string config = "[workbench]\nhost = " + host + "\ntoken = " +
      token + "\n";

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
                        "Failed to change Databricks config file mode");
      LOG_ERROR(error);
   }

   // Tokens expire, so we need to refresh them periodically.
   //
   // TODO: Use the actual token expiry timestamp to schedule this more
   // intelligently.
   module_context::scheduleDelayedWork(boost::posix_time::minutes(5),
                                       refreshCredentialsAsync);
}

void refreshCredentialsAsync()
{
   if (s_databricksHost.empty() || s_databricksConfigFile.isEmpty())
   {
      LOG_DEBUG_MESSAGE("Can't refresh Databricks credentials with an empty "
                        "DATABRICKS_HOST or DATABRICKS_CONFIG_FILE");
      return;
   }

   const std::string method("/oauth_token");
   json::Array params;
   params.push_back(s_databricksHost + "/oidc");
   params.push_back("all-apis offline_access");
   json::JsonRpcRequest request;
   request.method = method;
   request.params = params;

   server_rpc::invokeServerRpcAsync(
      method, request.toJsonObject(),
      [=](const json::Value& rpcResult)
      {
         handleOAuthTokenRpcResult(s_databricksConfigFile, s_databricksHost,
                                   rpcResult);
      },
      [](const Error& error)
      {
         // Note: this handler is for errors in the RPC layer, not error RPC
         // responses. Not much we can do but log.
         LOG_ERROR(error);
      });
}

core::Error initialize()
{
   s_databricksEnabled = session::options().getBoolOverlayOption(kDatabricksEnabled);

   using namespace module_context;
   events().onSessionInfo.connect(onSessionInfo);

   // Check if there are Workbench-managed Databricks credentials.
   const std::string databricksEnv = system::getenv("DATABRICKS_CONFIG_FILE");
   if (databricksEnv.find("posit-workbench") != std::string::npos)
   {
      s_databricksHost = system::getenv("DATABRICKS_HOST");
      s_databricksConfigFile = FilePath(databricksEnv);

      Error error = s_databricksConfigFile.getParent().ensureDirectory();
      if (error)
      {
         return error;
      }

      LOG_INFO_MESSAGE("Attempting to write Databricks configuration into " +
                       s_databricksConfigFile.getAbsolutePath());

      // We don't need to stall session startup for this, because the worst that
      // can happen is that DATABRICKS_CONFIG_FILE is absent for a brief window
      // when the session starts.
      refreshCredentialsAsync();
   }
   else if (!databricksEnv.empty())
   {
      // This might happen if a user has DATABRICKS_CONFIG_HOME set in their
      // Bash profile or on the underlying Kubernetes/Slurm job.
      LOG_INFO_MESSAGE("Detected existing Databricks configuration in " +
                       databricksEnv + ", skipping");
   }

   // register rpc functions
   core::ExecBlock initBlock;
   initBlock.addFunctions()
     (boost::bind(module_context::registerRpcMethod, "databricks_request", databricksGetRpc))
     (boost::bind(module_context::sourceModuleRFile, "SessionDatabricks.R"))
   ;
   return initBlock.execute();
}

} // namespace databricks
} // namespace modules
} // namespace session
} // namespace rstudio
