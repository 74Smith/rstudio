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
#include <boost/algorithm/string.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/Error.hpp>
#include <core/FileSerializer.hpp>

#include <core/json/JsonRpc.hpp>

#include <core/KeyValuePairCollection.hpp>

#include <core/r_util/RVersionsPosix.hpp>

#include <core/text/DcfParser.hpp>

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

boost::shared_ptr<r_util::RVersion> parseREntry(const std::string& rEntryStr)
{
   std::map<std::string, std::string> fields;
   std::string err;

   boost::shared_ptr<r_util::RVersion> pVersion;

   Error error = text::parseDcfFile(rEntryStr, true, &fields, &err);
   if (error)
   {
      return pVersion;
   }

   const std::string& path = fields["Path"];
   FilePath rPath = FilePath(path);

   if (path.empty() || !rPath.exists())
   {
      LOG_ERROR_MESSAGE("Invalid R path specified in /etc/rstudio/r-versions: " + path +
                        "This version of R will be skipped");
      return pVersion;
   }

   pVersion.reset(new r_util::RVersion);

   const std::string& env = fields["Env"];
   if (!env.empty())
   {
      KeyValuePairCollection envVars;
      if (!envVars.parse(env))
      {
         LOG_ERROR_MESSAGE("Invalid environment variables specified in /etc/rstudio/r-versions: " + env +
                           "Setting environment variables to empty");
      }
      else
      {
         std::map<std::string, std::string> envVarsMap = envVars.getMap();

         core::system::Options environment(envVarsMap.begin(), envVarsMap.end());
         pVersion->setEnvironment(environment);
      }
   }

   const std::string& label = fields["Label"];
   pVersion->setLabel(label);

   pVersion->setHomeDir(rPath);

   const std::string& module = fields["Module"];
   pVersion->setModule(module);

   const std::string& script = fields["Script"];
   pVersion->setPrelaunchScript(script);

   return pVersion;
}

void parseRVersionsFile(const std::string& contents,
                        std::vector<FilePath> *pRPaths,
                        std::vector<r_util::RVersion> *pREntries)
{
   // split the file contents by two newlines
   // each entry will be treated as its own dcf file
   // this will allow every R entry to use dcf format
   // which is easy to understand and use
   size_t pos = 0;
   while (pos < contents.size() - 1)
   {
      size_t lastFoundPos = contents.find("\n\n", pos);
      if (lastFoundPos == std::string::npos)
         lastFoundPos = contents.size() - 1;

      std::string rEntry = contents.substr(pos, lastFoundPos - pos);

      // check if the lines are all comments or whitespace
      // if so, then we will skip this entry
      bool skipEntry = true;
      std::vector<std::string> rEntryLines;
      boost::algorithm::split(rEntryLines, rEntry, boost::is_any_of("\n"));
      BOOST_FOREACH(const std::string& line, rEntryLines)
      {
         std::string trimmedLine = string_utils::trimWhitespace(line);

         // check if line is a comment or purely whitespace
         if (trimmedLine.empty() || (trimmedLine.size() > 0 && trimmedLine.at(0) == '#'))
            continue;

         skipEntry = false;
         break;
      }

      if (!skipEntry)
      {
         boost::shared_ptr<r_util::RVersion> pVersion = parseREntry(rEntry);

         if (pVersion)
         {
            // dcf parser was successful, so push back the parsed RVersion
            pREntries->push_back(*pVersion);
         }
         else
         {
            // dcf parse failed, so treat each line as a regular file path (legacy mode)
            BOOST_FOREACH(const std::string& line, rEntryLines)
            {
               if (boost::algorithm::starts_with(line, "#"))
                  continue;

               FilePath dirPath(line);
               if (dirPath.isDirectory())
               {
                  pRPaths->push_back(dirPath);
               }
               else
               {
                  LOG_ERROR_MESSAGE(
                     "R version specified in /etc/rstudio/r-versions does not "
                     "point to a valid directory: " + line);
               }
            }
         }
      }

      pos = lastFoundPos + 2;
   }
}

} // anonymous namespace

std::vector<core::r_util::RVersion> cachedVersions;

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
   std::vector<r_util::RVersion> rEntries;
   FilePath userRDirsPath("/etc/rstudio/r-versions");
   if (userRDirsPath.exists())
   {
      std::string contents;
      Error error = core::readStringFromFile(userRDirsPath, &contents, string_utils::LineEndingPosix);
      if (!error)
      {
         parseRVersionsFile(contents, &rHomeDirs, &rEntries);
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
            rEntries,
            getServerBoolOption(kServerRVersionsScan),
            FilePath(server::options().rldpathPath()),
            server::options().rsessionLdLibraryPath());

   // cache the versions that we just found for any in-proc routine that
   // needs to read them
   cachedVersions = versions;

   // override the system version with the closest match of enumerated versions
   // this allows the system default version to pick up any environment overrides
   // specified in the r versions file
   r_util::RVersion overrideVersion = r_util::selectVersion(sysVersion.number(),
                                                            sysVersion.homeDir().absolutePath(),
                                                            versions);
   server::r_environment::overrideSystemRVersion(overrideVersion);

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

std::vector<core::r_util::RVersion> getCachedVersions()
{
   return cachedVersions;
}

} // namespace r_versions
} // namespace server
} // namespace rstudio

