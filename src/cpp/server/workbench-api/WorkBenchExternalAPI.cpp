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

/*
Errors including header files here: 
#include errors detected based on information provided by the configurationProvider setting. 
Squiggles are disabled for this translation unit 
(/home/parallels/Rstudio/rstudio-pro/src/cpp/server/workbench-api/WorkBenchExternalAPI.cpp).
*/
#include <boost/format.hpp>
#include <boost/foreach.hpp>
#include <boost/algorithm/string/predicate.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

#include <core/activation/Activation.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>
#include <core/PeriodicCommand.hpp>

#include <core/text/TemplateFilter.hpp>

#include <core/system/Process.hpp>
#include <core/system/Xdg.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>

#include <monitor/metrics/Utilization.hpp>
#include <monitor/metrics/ProcessInfo.hpp>

#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>
#include <server/ServerScheduler.hpp>

#include "monitor/MonitorConstants.hpp"
#include "ServerJobLauncher.hpp"
#include "ServerActivation.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace workbench_external_api {

struct Version
{
   Version()
      : path("/external/version"),
        contents("version: #version#\n"
                 "version_major: #version_major#\n"
                 "version_minor: #version_minor#\n"
                 "version_patch: #version_patch#\n"
                 "version_suffix: #version_suffix#\n"
                 "build_type: #build_type#")
   {
   }

   Version(const std::string& path, const std::string& contents)
      : path(path), contents(contents)
   {
   }
   std::string path;
   std::string contents;
};

void handleRequest(const std::string& versionPath,
                   const std::string& versionContents,
                   boost::shared_ptr<http::AsyncConnection> ptrConnection)
{
   //so what else do we need except v1,v2 and v3?
   if(versionPath == "/external/v1/version")
   {
      writeV1Response(versionContents,ptrConnection);
   }
   if(versionPath == "/external/v2/version")
   {
      writeV2Response(versionContents,ptrConnection);
   }
   if(versionPath == "/external/v3/version")
   {
      writeV3Response(versionContents,ptrConnection);  
   }
}


Error initialize()
{  
   //For Auth part, will start implementing after discussing with Maria.
   if (!server::options().serverOffline() &&
       server::getServerBoolOption(kServerHealthCheckEnabled))
   {  
      //for URI endpoint, we need to read in from file or just use the default one?
      Version version;  
      uri_handlers::add(
               version.path,
               boost::bind(handleRequest,version.path,version.contents,_1));
      
   }

   return Success();
}

} // namespace workbench_external_api
} // namespace server
} // namespace rstudio