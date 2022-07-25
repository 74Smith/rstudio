/*
 * VersionEndpoint.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include "VersionEndpoint.hpp"
#include "server-config.h"
#include "AuthToken.hpp"

#include <server/ServerUriHandlers.hpp>

#include <shared_core/json/Json.hpp>

#include <core/Log.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace external_api {
namespace version{

void writeResponse(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{ 
   json::Object responseJson;
   std::string buildNumber = RSTUDIO_VERSION_SUFFIX;

   // split on +
   int prefix = buildNumber.find('+')+1;
   buildNumber = buildNumber.substr(prefix,buildNumber.size()-prefix);

   // Add fields that match the spec
   responseJson["version"] = RSTUDIO_VERSION;
   responseJson["version_major"] = RSTUDIO_VERSION_MAJOR;
   responseJson["version_minor"] = RSTUDIO_VERSION_MINOR;
   responseJson["version_patch"] = RSTUDIO_VERSION_PATCH;
   responseJson["version_build_number"] = buildNumber;
   responseJson["version_release_name"] = RSTUDIO_RELEASE_NAME;
   responseJson["build_type"] = RSTUDIO_BUILD_TYPE;
   
   // Put JSON object into response and send
   ptrConnection->response().setNoCacheHeaders();
   ptrConnection->response().setContentType("application/json");
   std::stringstream str;
   responseJson.writeFormatted(str);
   ptrConnection->response().setBody(str);
   ptrConnection->writeResponse();
}

void handleVersionRequest(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{   
   handleV1VersionRequest(ptrConnection);
}

void handleV1VersionRequest(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   AuthToken auth;
   Error error = AuthToken::parseAuthToken(ptrConnection,&auth);

   if (error)
   {
      LOG_ERROR(error);
      ptrConnection->writeError(error);
      ptrConnection->writeResponse();
      return;
   }

   if (!auth.isAuthorized("version"))
   {
      ptrConnection->response().setStatusCode(http::status::Unauthorized);
      ptrConnection->writeResponse();
      return;
   }

   writeResponse(ptrConnection);
}

} // namespace version
} // namespace external_api
} // namespace server
} // namespace rstudio
