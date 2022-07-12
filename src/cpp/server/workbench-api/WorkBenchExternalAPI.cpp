/*
 * WorkBenchExternalAPI.cpp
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

#include "WorkBenchExternalAPI.hpp"
#include "WorkBenchVersionAPI.hpp"

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <sstream>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerScheduler.hpp>

using namespace rstudio::core;
using namespace boost::placeholders;


namespace rstudio {
namespace server {
namespace workbench_external_api {

namespace {
void handleRequest(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{   
    std::string endpoint = ptrConnection->request().uri();
    //split URI and getthe endpoint
    std::vector<std::string> URIs;
    std::istringstream iss(endpoint);
    std::string token;

    while(getline(iss,token,'/'))
    {
         URIs.push_back(token);
    }
    
    //check the endpoint
    std::string endpointBack = URIs.back();
    URIs.pop_back();

    if (endpointBack == "version")
    {   
        std::string currentVersion = URIs.back();
        version::handleRequest(currentVersion,ptrConnection);
    }

}
}

Error initialize()
{  
   
   //For Auth part, will start implementing after discussing with Maria.
   /*
       if(!Auth()) return Error;
   */

   if (!server::options().serverOffline() &&
       server::getServerBoolOption(kServerHealthCheckEnabled))
   {  

      uri_handlers::add(
               "/external",
               boost::bind(handleRequest, _1));
      
   }

   return Success();
}

} // namespace workbench_external_api
} // namespace server
} // namespace rstudio