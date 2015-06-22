/*
 * MultiVersion.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include "MultiVersion.hpp"

#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/r_util/RVersionsPosix.hpp>

#include <session/SessionOptions.hpp>
#include <session/SessionModuleContext.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace multi_version {

namespace {

void onSessionInfo(json::Object* pSessionInfo)
{
   // note the current version and home directory
   (*pSessionInfo)["r_version"] = module_context::rVersion();
   (*pSessionInfo)["r_home_dir"] = module_context::rHomeDir();

   // see if we have multiple versions
   json::Array versionsJson;
   FilePath versionsPath = options().rVersionsPath();
   if (!versionsPath.empty())
   {
      // read the available versions from the versions file
      std::vector<r_util::RVersion> versions;
      Error error = r_util::readRVersionsFromFile(versionsPath, &versions);
      if (!error)
      {
         BOOST_FOREACH(const r_util::RVersion& version, versions)
         {
            json::Object versionSpecJson;
            versionSpecJson["version"] = version.number();
            versionSpecJson["r_home"] = version.homeDir().absolutePath();
            versionsJson.push_back(versionSpecJson);
         }
      }
      else
      {
         LOG_ERROR(error);
      }
   }

   (*pSessionInfo)["multi_version"] = versionsJson.size() > 1;
   (*pSessionInfo)["available_r_versions"] = versionsJson;
}

} // anonymous namespace

Error initialize()
{
   module_context::events().onSessionInfo.connect(onSessionInfo);

   return Success();
}


} // namespace multi_session
} // namespace modules
} // namespace session
} // namespace rstudio
