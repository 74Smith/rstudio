/*
 * SessionAuditedJobs.cpp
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
#include "SessionAuditedJobs.hpp"

#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionServerRpc.hpp>

#include <shared_core/json/Json.hpp>

#include <core/json/JsonRpc.hpp>
#include <core/gatekeeper/GateFeatures.hpp>
#include <core/system/Environment.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace audited_jobs {
   
bool s_auditedJobsEnabled = false;
bool s_licenseTierChecked = false; // Have we tried to check audited jobs against the license tier yet?

// only enable if we've also checked that audited jobs is supported by the license
bool auditedJobsEnabled()
{
   return s_licenseTierChecked && s_auditedJobsEnabled;
}

void handleRpcResult(const json::Value& rpcResult)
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

   s_auditedJobsEnabled = response.result().getBool();
}

core::Error initialize()
{
   s_auditedJobsEnabled = session::options().getBoolOverlayOption(kAuditedJobsEnabled);

   // Only bother checking if license allows audited jobs if it's been enabled
   if (s_auditedJobsEnabled)
   {
      std::string method("/feature_allowed");
      json::JsonRpcRequest request;
      
      request.method = method;

      json::Array params;
      params.push_back(kFeatureAuditedJobs);
      request.params = params;

      server_rpc::invokeServerRpcAsync(
         method, request.toJsonObject(),
         [=](const json::Value& rpcResult)
         {
            s_licenseTierChecked = true;
            handleRpcResult(rpcResult);
         },
         [](const Error& e)
         {
            // Note: this handler is for errors in the RPC layer, not error RPC
            // responses. Not much we can do but log. In theory one could
            // circumvent the license check for the audited jobs check by
            // intentionally misconfiguring Workbench's
            // launcher-callback-address setting, but this would break other
            // advanced features so I'm not sure it's worth worrying about.
            s_licenseTierChecked = true;
            Error error = e;
            error.addProperty("description", "Failed to verify license tier");
            LOG_ERROR(error);
         });
   }
   return Success();
}
   
} // namespace audited_jobs
} // namespace modules
} // namespace session
} // namespace rstudio
