/*
 * FeatureGating.cpp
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

#include <core/activation/Activation.hpp>

#include <server/gatekeeper/FeatureGating.hpp>
#include <server/gatekeeper/Gatekeeper.hpp>
#include <server/session/ServerSessionRpc.hpp>

namespace rstudio {
namespace server {
namespace gatekeeper {

using namespace core;

std::string getLicenseTierSimpleWarning(core::gatekeeper::Feature feature)
{
   return gatekeeper().getSimpleFeatureRestrictedText(feature);
}

std::string getFeatureSetString(LicenseTier tier)
{
   return gatekeeper().getFeatureSetString(tier);
}

// Logs a warning if the feature isn't allowed and returns whether or not the feature is allowed
bool isFeatureAllowed(core::gatekeeper::Feature feature, bool logWarning)
{
   return gatekeeper().isFeatureAllowed(feature, logWarning);
}

bool isFeatureAllowed(core::gatekeeper::Feature feature, Error* pError)
{
   return gatekeeper().isFeatureAllowed(feature, pError);
}

void handleIsFeatureAllowed(const http::Request& request,
                            http::Response* pResponse)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse feature_allowed RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   if (rpcRequest.params.getSize() == 0 || !rpcRequest.params[0].isString())
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Missing or invalid RPC parameters", ERROR_LOCATION);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   std::string requestedFeature = rpcRequest.params[0].getString();
   core::gatekeeper::Feature feature = core::gatekeeper::getFeatureForString(requestedFeature);
   bool isAllowed = gatekeeper().isFeatureAllowed(feature, true);

   json::JsonRpcResponse response;
   response.setResult(isAllowed);
   json::setJsonRpcResponse(response, pResponse);

   LOG_DEBUG_MESSAGE("/feature_allowed RPC result for " + requestedFeature + ": " + (isAllowed ? "true" : "false"));
}

Error initialize()
{
   // Logging feature sets only makes sense for modern licenses
   if (!activation::isLegacyLicense())
   {
      activation::LicenseTier tier;
      activation::getLicenseTier(&tier);
      LOG_INFO_MESSAGE("Feature Set for " + core::activation::getLicenseTierString(tier) + " license: " + getFeatureSetString(tier));
   }

   auto getIdToken = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleIsFeatureAllowed(pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHandler("/feature_allowed", getIdToken);

   return Success();
}

} // namespace gatekeeper
} // namespace server
} // namespace rstudio
