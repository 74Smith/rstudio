/*
 * ServerRVersions.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include "ServerRVersions.hpp"

#include <boost/foreach.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/Error.hpp>
#include <core/FileSerializer.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/r_util/RVersionsPosix.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include "ServerUserProfiles.hpp"
#include "ServerREnvironment.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace r_versions {
  
namespace {

// static list of versions populated at startup
std::vector<r_util::RVersion> s_versions;


json::Object rVersionToJson(const r_util::RVersion& version)
{
   json::Object versionJson;
   versionJson["number"] = version.number();
   versionJson["directory"] = version.directory();
   versionJson["environment"] = json::toJsonObject(version.environment());
   return versionJson;
}

r_util::RVersion rVersionFromJson(const json::Object& versionJson)
{
   std::string number, directory;
   json::Object environmentJson;
   Error error = json::readObject(versionJson,
                                  "number", &number,
                                  "directory", &directory,
                                  "environment", &environmentJson);
   if (error)
   {
      LOG_ERROR(error);
      return r_util::RVersion();
   }

   r_util::RVersion version(number,
                            directory,
                            json::optionsFromJson(environmentJson));
   return version;
}

json::Array versionsAsJson()
{
   json::Array versionsJson;
   std::transform(s_versions.begin(),
                  s_versions.end(),
                  std::back_inserter(versionsJson),
                  rVersionToJson);
   return versionsJson;
}

// set a fallback R environment (for the case where there are no
// versions of R on the machine located on the PATH or specified
// by rsession-which-r)
void setFallbackREnvironment()
{
   // first see if there is a version specified in /etc/rstudio/profiles [*]
   r_util::EnvironmentVars rVars = user_profiles::defaultREnvironment();
   if (rVars.empty())
   {
      // if not take our most recent available R version.
      if (s_versions.size() > 0)
         rVars = s_versions[0].environment();
   }

   // set fallback if we've got it
   if (!rVars.empty())
      r_environment::setFallbackVariables(rVars);
}

} // anonymous namespace

void handleGetRVersionsRequest(const core::json::JsonRpcRequest& request,
                               core::json::JsonRpcResponse* pResponse)
{
   pResponse->setResult(versionsAsJson());
}


Error initialize()
{
   // home dirs referenced in user profiles
   std::vector<FilePath> otherRHomeDirs = user_profiles::rHomeDirs();

   // read additional user-specified R home directories
   FilePath userRDirsPath("/etc/rstudio/r-versions");
   if (userRDirsPath.exists())
   {
      std::vector<std::string> userDirList;
      Error error = core::readStringVectorFromFile(userRDirsPath, &userDirList);
      if (!error)
      {
         BOOST_FOREACH(const std::string& dir, userDirList)
         {
            if (boost::algorithm::starts_with(dir, "#"))
               continue;

            FilePath dirPath(dir);
            if (dirPath.isDirectory())
            {
               otherRHomeDirs.push_back(dirPath);
            }
            else
            {
               LOG_ERROR_MESSAGE(
                  "R version specified in /etc/rstudio/r-versions does not "
                  "point to a valid directory: " + dirPath.absolutePath());
            }
         }
      }
      else
      {
         LOG_ERROR(error);
      }
   }

   // scan for available R versions
   using namespace r_util;
   s_versions = r_util::enumerateRVersions(
            otherRHomeDirs,
            FilePath(server::options().rldpathPath()),
            server::options().rsessionLdLibraryPath());

   // sort the versions
   std::sort(s_versions.begin(),
             s_versions.end(),
             !boost::bind(r_util::compareVersion, _1, _2));

   // set fallback environemnt
   setFallbackREnvironment();

   // convert to json and write to file (for debugging)
   std::ostringstream ostr;
   json::writeFormatted(versionsAsJson(), ostr);
   FilePath versionsFile = server::getServerPathOption(kRVersionsPath);
   Error error = core::writeStringToFile(versionsFile, ostr.str());
   if (error)
      LOG_ERROR(error);

   // success!
   return Success();
}

} // namespace r_versions
} // namespace server
} // namespace rstudio

