/*
 * AwsCredentials.cpp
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
#include <session/SessionServerRpc.hpp>

#include "AwsCredentials.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace aws_credentials {

namespace {

void handleRpcResult(const FilePath& tokenFile, const json::Value& rpcResult)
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

   if (response.error().isObject())
   {
      json::Object err = response.error().getObject();
      int code = err["code"].getInt();
      if (code != json::errc::ExecutionError)
      {
         LOG_ERROR_MESSAGE("JSON RPC error: " + err["message"].getString());
         return;
      }

      // Execution errors have a nested error object.
      json::Object subErr = err["error"].getObject();

      // Probably a database error.
      LOG_ERROR_MESSAGE("JSON RPC error: " + subErr["message"].getString());
      return;
   }

   if (!response.result().getBool())
   {
      // No ID token for this user.
      return;
   }

   std::string token;
   Error error = response.getField("token", &token);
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
                                       refreshCredentialsAsync);
}

// Store the token file as a global so other modules can call
// refreshCredentialsAsync() without needing to know it.
FilePath s_tokenFile;

} // anonymous namespace

void refreshCredentialsAsync()
{
   if (s_tokenFile.isEmpty())
   {
      return;
   }

   std::string method("/id_token");
   json::JsonRpcRequest request;
   request.method = method;

   server_rpc::invokeServerRpcAsync(method, request.toJsonObject(),
                                    [=](const json::Value& rpcResult)
                                    {
                                       handleRpcResult(s_tokenFile, rpcResult);
                                    },
                                    [](const Error& error)
                                    {
                                       // Note: this handler is for errors in
                                       // the RPC layer, not error RPC
                                       // responses. Not much we can do but log.
                                       LOG_ERROR(error);
                                    });
}

Error initialize()
{
   // AWS Credential forwarding is feature-gated by license tier.
   // Gating occurs in the server so we don't make any gating checks here

   Error error = module_context::sourceModuleRFile("CloudCredentials.R");
   if (error)
   {
      return error;
   }

   std::string tokenFileEnv = system::getenv("AWS_WEB_IDENTITY_TOKEN_FILE");
   if (tokenFileEnv.empty())
   {
      // No credentials to manage.
      return Success();
   }

   // Avoid overwriting existing credentials that are not managed by Workbench.
   // This might occur e.g. when an administrator is using IAM Roles for Service
   // Accounts on EKS -- we don't want to erase what has already been
   // consciously provided.
   //
   // Note that we can't just check if this exists, because environment
   // variables persist when sessions are suspended. Instead, we explicitly
   // check for a path we know we own.
   if (tokenFileEnv.find("posit-workbench") == std::string::npos)
   {
      LOG_INFO_MESSAGE("Detected existing AWS credentials in " + tokenFileEnv +
                       ", skipping");
      return Success();
   }

   s_tokenFile = FilePath(tokenFileEnv);

   error = s_tokenFile.getParent().ensureDirectory();
   if (error)
   {
      return error;
   }

   LOG_INFO_MESSAGE("Attempting to write a token for AWS credentials into " +
                    s_tokenFile.getAbsolutePath());

   // We don't need to stall session startup for this, because the worst that
   // can happen is that AWS_WEB_IDENTITY_TOKEN_FILE is absent for a brief
   // window when the session starts.
   refreshCredentialsAsync();

   return Success();
}

} // namespace aws_credentials
} // namespace modules
} // namespace session
} // namespace rstudio
