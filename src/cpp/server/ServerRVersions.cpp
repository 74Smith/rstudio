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

#include <session/SessionProcessConfigFilter.hpp>

#include <server/ServerSessionManager.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "ServerUserProfiles.hpp"
#include "ServerREnvironment.hpp"

#include "server-config.h"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace r_versions {
  
namespace {

// set a fallback R version (for the case where there are no
// versions of R on the machine located on the PATH or specified
// by rsession-which-r)
void setFallbackRVersion(const std::vector<r_util::RVersion>& versions)
{
   // first see if there is a version specified in /etc/rstudio/profiles [*]
   r_util::RVersion rVersion = user_profiles::defaultRVersion();
   if (rVersion.empty())
   {
      // if not take our most recent available R version.
      if (versions.size() > 0)
         rVersion = versions[0];
   }

   // set fallback if we've got it
   if (!rVersion.empty())
      r_environment::setFallbackVersion(rVersion);
}

void filterSessionLaunchProfile(core::r_util::SessionLaunchProfile* pProfile)
{
   if (getServerBoolOption(kServerRVersionsMultiple))
   {
      // ensure that the user is allowed to have multiple R versions
      using namespace user_profiles;
      UserProfile profile = profileForUser(pProfile->context.username);
      if (profile.rVersionsMultiple == boost::none ||
          profile.rVersionsMultiple.get() == true)
      {
         core::system::setenv(
           &(pProfile->config.environment),
           kRStudioRVersionsPath,
           server::getServerPathOption(kRVersionsPath).absolutePath());
      }
   }
}

} // anonymous namespace

Error initialize()
{
   // bail if multi-version is disabled
   if (!getServerBoolOption(kServerRVersionsMultiple))
   {
      // remove any existing r_versions file when it's disabled
      FilePath versionsPath = server::getServerPathOption(kRVersionsPath);
      Error error = versionsPath.removeIfExists();
      if (error)
         LOG_ERROR(error);

      return Success();

   }

   // first collect other R home dirs we know about
   std::vector<FilePath> rHomeDirs;

   // see if there is a detectable system R
   std::string errMsg;
   core::r_util::RVersion sysVersion;
   if (server::r_environment::detectSystemRVersion(&sysVersion, &errMsg))
      rHomeDirs.push_back(sysVersion.homeDir());

   // copy home dirs referenced in user profiles
   std::vector<FilePath> profileHomeDirs = user_profiles::rHomeDirs();
   std::copy(profileHomeDirs.begin(),
             profileHomeDirs.end(),
             std::back_inserter(rHomeDirs));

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
               rHomeDirs.push_back(dirPath);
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
   std::vector<r_util::RVersion> versions = r_util::enumerateRVersions(
            rHomeDirs,
            getServerBoolOption(kServerRVersionsScan),
            FilePath(server::options().rldpathPath()),
            server::options().rsessionLdLibraryPath());

   // set fallback R version
   setFallbackRVersion(versions);

   // install a session launch profile filter to pass along the kRVersionsPath
   sessionManager().addSessionLaunchProfileFilter(filterSessionLaunchProfile);

   // set a process config filter
   server::setProcessConfigFilter(session::processConfigFilter(versions,
            getServerBoolOption(kServerProjectSharing),
            server::options().getOverlayOption(kSharedStoragePath)));

   // convert to json and write to file (for later reading by
   // the config filter for session launches and rsession for
   // presenting a list of available versions in the IDE)
   Error error = r_util::writeRVersionsToFile(
                           server::getServerPathOption(kRVersionsPath),
                           versions);
   if (error)
      LOG_ERROR(error);

   // success!
   return Success();
}

} // namespace r_versions
} // namespace server
} // namespace rstudio

