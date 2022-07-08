/*
 * WorkBenchVersionAPI.cpp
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

/*
Errors including header files here: 
#include errors detected based on information provided by the configurationProvider setting. 
Squiggles are disabled for this translation unit 
(/home/parallels/Rstudio/rstudio-pro/src/cpp/server/workbench-api/WorkBenchExternalAPI.cpp).
*/
#include "WorkBenchVersionAPI.hpp"

#include <boost/format.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

#include <shared_core/json/Json.hpp>

using namespace rstudio::core;


void handleRequest(const std::vector<std::string>& URIs,
                   boost::shared_ptr<http::AsyncConnection> ptrConnection)
{   
    //check the version
    if(URIS.back() == "v1")
    {
        writeV1Response(ptrConnection);
    }
}

void writeV1Response(boost::shared_ptr<http::AsyncConnection> ptrConnection)
{ 
   json::Object responseJson;
   
   // Add fields that match the spec
   responseJson["version"] = formatStat(RSTUDIO_VERSION);
   responseJson["version_major"] = formatStat(RSTUDIO_VERSION_MAJOR);
   responseJson["version_minor"] = formatStat(RSTUDIO_VERSION_MINOR);
   responseJson["version_patch"] = formatStat(RSTUDIO_VERSION_PATCH);
   responseJson["version_suffix"] = formatStat(RSTUDIO_VERSION_SUFFIX);
   responseJson["build_type"] = formatStat(RSTUDIO_BUILD_TYPE);
   
   // Put JSON object into response and send
   pConnection->response().setNoCacheHeaders();
   pConnection->response().setContentType("application/json");
   std::stringstream str;
   responseJson.writeFormatted(str);
   pConnection->response().setBody(str);
   pConnection->writeResponse();
}
