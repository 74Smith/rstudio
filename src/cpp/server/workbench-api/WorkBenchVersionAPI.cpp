/*
 * ServerHealthCheck.hpp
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

using namespace rstudio::core;


void writeV1Response(const std::string& versionContent,
                     boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   http::Response* pResponse = &ptrConnection->response();

   std::map<std::string,std::string> vars;
   
   vars["version"] = formatStat(RSTUDIO_VERSION);
   vars["version_major"] = formatStat(RSTUDIO_VERSION_MAJOR);
   vars["version_minor"] = formatStat(RSTUDIO_VERSION_MINOR);
   vars["version_patch"] = formatStat(RSTUDIO_VERSION_PATCH);
   vars["version_suffix"] = formatStat(RSTUDIO_VERSION_SUFFIX);
   vars["build_type"] = formatStat(RSTUDIO_BUILD_TYPE);
   
   // get the health check template
   if (boost::algorithm::starts_with(versionContent, "<?xml"))
      pResponse->setContentType("text/xml");
   else
      pResponse->setContentType("text/plain");

   // return the status
   pResponse->setNoCacheHeaders();
   pResponse->setBody(versionContent, text::TemplateFilter(vars));

   ptrConnection->writeResponse();
}

void writeV2Response(const std::string& versionContent,
                     boost::shared_ptr<http::AsyncConnection> ptrConnection)
{

}
   
void writeV3Response(const std::string& versionContent,
                     boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
         
}
