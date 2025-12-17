/*
 * ServerUserProfiles.cpp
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

#include "ServerUserProfiles.hpp"
#include "ServerRVersions.hpp"

#include <unordered_map>

#include <boost/foreach.hpp>
#include <boost/format.hpp>
#include <boost/make_shared.hpp>
#include <boost/tokenizer.hpp>
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/ini_parser.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/Thread.hpp>
#include <core/system/Environment.hpp>
#include <core/system/PosixUser.hpp>
#include <core/system/User.hpp>
#include <core/system/Xdg.hpp>
#include <core/r_util/RVersionsPosix.hpp>

#include <session/SessionConstants.hpp>
#include <session/SessionWorkspaces.hpp>
#include <session/SessionOptionsOverlay.hpp>

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/session/ServerSessionManager.hpp>

#include <server_core/launcher/LauncherConstants.hpp>

#include "ServerREnvironment.hpp"

#include "server-config.h"

using namespace rstudio::core;
using namespace boost::property_tree;

namespace rstudio {
namespace server {
namespace user_profiles {
namespace {

constexpr const char* const kPositronEnforcedSettingsPathKey = "positron-enforced-settings";

typedef std::vector<std::pair<std::string,std::string> > EnvironmentVars;

template<typename T>
void applyLimit(const T& from, T* pTo)
{
   if (from != 0)
      *pTo = from;
}

void mergeProfile(const UserProfile& from, UserProfile* pTo)
{
   if (!from.rVersion.empty())
      pTo->rVersion = from.rVersion;

   if (from.rVersionsMultiple != boost::none)
      pTo->rVersionsMultiple = from.rVersionsMultiple.get();

   if (from.sessionLimit != boost::none)
      pTo->sessionLimit = from.sessionLimit.get();

   if (from.sessionTimeoutMinutes != boost::none)
      pTo->sessionTimeoutMinutes = from.sessionTimeoutMinutes.get();

   if (from.sessionTimeoutKillHours != boost::none)
      pTo->sessionTimeoutKillHours = from.sessionTimeoutKillHours.get();

   if (!core::system::isCpuAffinityEmpty(from.limits.cpuAffinity))
      pTo->limits.cpuAffinity = from.limits.cpuAffinity;

   applyLimit(from.limits.priority, &(pTo->limits.priority));
   applyLimit(from.limits.niceLimit, &(pTo->limits.niceLimit));
   applyLimit(from.limits.memoryLimitBytes, &(pTo->limits.memoryLimitBytes));
   applyLimit(from.limits.stackLimitBytes, &(pTo->limits.stackLimitBytes));
   applyLimit(from.limits.userProcessesLimit, &(pTo->limits.userProcessesLimit));
   applyLimit(from.limits.cpuLimit, &(pTo->limits.cpuLimit));
   applyLimit(from.limits.filesLimit, &(pTo->limits.filesLimit));

   if (from.positronEnforcedSettingPath.has_value())
      pTo->positronEnforcedSettingPath = from.positronEnforcedSettingPath.value();

   if (from.positronEnforcedSettings != nullptr)
      pTo->positronEnforcedSettings = from.positronEnforcedSettings;
}

void logAffinityStringWarning(const std::string& affinityStr)
{
   std::string profiles = core::system::xdg::systemConfigFile("profiles").getAbsolutePath();
   boost::format fmt("Invalid cpu-affinity string in " + profiles + ": "
                     "\"%1%\". This machine has %2% addressable CPUs.");
   std::string msg = boost::str(fmt % affinityStr % core::system::cpuCount());
   LOG_WARNING_MESSAGE(msg);
}

core::system::CpuAffinity parseCpuAffinity(const std::string& affinityStr)
{
   // get an empty cpu affinity for this machine
   core::system::CpuAffinity cpuAffinity = core::system::emptyCpuAffinity();

   // comma separated list of affinities
   using namespace boost;
   using namespace boost::algorithm;
   char_separator<char> comma(",");
   tokenizer<char_separator<char> > tokens(affinityStr, comma);
   BOOST_FOREACH(const std::string& token, tokens)
   {
      // check for a range
      std::size_t dashPos = token.find('-');
      if (dashPos != std::string::npos)
      {
         std::string beginStr = trim_copy(token.substr(0, dashPos));
         size_t begin = core::safe_convert::stringTo<std::size_t>(beginStr, 0);
         std::string endStr = trim_copy(token.substr(dashPos +1));
         size_t end = core::safe_convert::stringTo<size_t>(endStr, 0);

         if (begin > 0 && begin <= cpuAffinity.size() &&
             end > 0 && end <= cpuAffinity.size() &&
             begin <= end)
         {
            for (size_t i = (begin-1); i < end; i++)
               cpuAffinity[i] = true;
         }
         else
         {
            logAffinityStringWarning(affinityStr);
         }
      }
      else
      {
         // check for a plain number
         size_t cpu = core::safe_convert::stringTo<size_t>(trim_copy(token), 0);
         if (cpu > 0 && cpu <= cpuAffinity.size())
         {
            cpuAffinity[cpu - 1] = true;
         }
         else
         {
            logAffinityStringWarning(affinityStr);
         }
      }
   }

   return cpuAffinity;
}

class UserProfiles final
{
public:
   UserProfiles() {}

   Error readProfiles()
   {
      {
         std::lock_guard<std::mutex> guard(cacheMutex_);
         userProfileCache_.clear();
      }

      using namespace boost::property_tree;
      LOCK_MUTEX(mutex_)
      {
         profileTree_.clear();

         profileFile_ = core::system::xdg::findSystemConfigFile(
               "server user profiles", "profiles").getAbsolutePath();
         if (FilePath::exists(profileFile_))
         {
            try
            {
               ini_parser::read_ini(profileFile_, profileTree_);
            }
            catch(boost::property_tree::ptree_error & e)
            {
               core::Error error(boost::system::errc::invalid_argument,"Error reading profile file: " + std::string(e.what()), ERROR_LOCATION);
               LOG_ERROR_MESSAGE(error.getMessage());
               return error;
            }
         }

         for(const ptree::value_type & child : profileTree_)
         {
            for(const ptree::value_type & val : child.second)
            {
               // Discover any R versions (we do this now so we can perform during
               // process initialialization when we have privillege)
               if (val.first == "r-version")
               {
                  addRVersion(boost::algorithm::trim_copy(val.second.data()));
               }

               // Check that any Positron enforced settings paths point to valid json files
               if (val.first == kPositronEnforcedSettingsPathKey)
               {
                  core::FilePath path(boost::algorithm::trim_copy(val.second.data()));
                  if (!path.isAbsolute())
                  {
                     core::FilePath(profileFile_).getParent();
                     path = core::FilePath(profileFile_).getParent().completePath(val.second.data());
                  }

                  auto it = positronEnforcedSettings_.find(path);
                  if(it != positronEnforcedSettings_.end())
                  {
                     // Already loaded this one
                     continue;
                  }

                  if (!path.exists())
                  {
                     core::Error error(boost::system::errc::no_such_file_or_directory, 
                        "Profiles configuration value " + std::string(kPositronEnforcedSettingsPathKey) + " points to a file that does not exist: " +
                         path.getAbsolutePath(), ERROR_LOCATION);
                     LOG_ERROR_MESSAGE(error.getMessage());
                     return error;
                  }

                  // Validate the JSON
                  //
                  // We are only checking if the JSON is valid here and not retaining the contents, because we don't want to use
                  // a lot of memory for settings associated with users who might not even log in. The settings will be read again
                  // when a Positron session is launched.
                  std::string fileContents;
                  core::Error error = readStringFromFile(path, &fileContents);
                  if (error)
                  {
                     ELOGF("Failed to read positron enforced settings file: {}. Inner Error {}",
                        path.getAbsolutePath(),
                        error.getMessage());
                     return error;
                  }

                  auto jsonObject = boost::make_shared<core::json::Object>();
                  error = jsonObject->parse(fileContents);
                  if (error)
                  {
                     ELOGF("Failed to parse json in positron enforced settings file: {}. Inner Error: {}",
                        path.getAbsolutePath(),
                        error.getMessage());
                     return error;
                  }

                  positronEnforcedSettings_[path] = jsonObject;
               }
            }
         }
      }
      END_LOCK_MUTEX

      return Success();
   }

   r_util::RVersion defaultRVersion()
   {
      LOCK_MUTEX(mutex_)
      {
         if (!getServerBoolOption(kLauncherSessionsEnabled))
         {
            // only scan for the default version if launcher sessions are not enabled
            // if launcher sessions are enabled, we don't care about the listed versions
            // on this server node since they are not applicable
            BOOST_FOREACH(const ptree::value_type& child, profileTree_)
            {
               std::string section = boost::algorithm::trim_copy(child.first);
               if (section == "*" && (child.second.size() != 0))
               {
                  UserProfile profile = profileFromNode(child.second);
                  if (!profile.rVersion.empty())
                     return rVersions_[profile.rVersion];
               }
            }
         }
      }
      END_LOCK_MUTEX

      // no default environment
      return r_util::RVersion();
   }

   UserProfile profileForUser(const std::string& username)
   {
      UserProfile userProfile;

      // Check the cache...
      {
         std::lock_guard<std::mutex> guard(cacheMutex_);
         auto cacheIt = userProfileCache_.find(username);
         if (cacheIt != userProfileCache_.end())
            return cacheIt->second;
      }

      LOCK_MUTEX(mutex_)
      {
         // spin through tree and progressively merge profile info
         BOOST_FOREACH(const ptree::value_type& child, profileTree_)
         {
            // only look at subtrees
            if (child.second.size() == 0)
            {
               LOG_WARNING_MESSAGE(
                  "Option in " + profileFile_ + " located "
                  "outside of a section: " + child.first + " = " +
                  child.second.data());
               continue;
            }

            // get name
            std::string name = boost::algorithm::trim_copy(child.first);

            // get user
            core::system::User user;
            Error error = core::system::getUserFromUsername(username, user);
            if (error)
            {
               LOG_ERROR(error);
               return UserProfile();
            }

            // process global and username block
            if (name == "*" || name == username)
            {
               mergeProfile(profileFromNode(child.second), &userProfile);
            }
            // process groups that the user belongs to
            else if (boost::algorithm::starts_with(name, "@"))
            {
               std::string group = name.substr(1);

               bool belongs = false;
               error = core::system::userBelongsToGroup(user,
                                                        group,
                                                        &belongs);
               if (error)
                  LOG_ERROR(error);

               if (belongs)
                  mergeProfile(profileFromNode(child.second), &userProfile);
            }
         }
      }
      END_LOCK_MUTEX

      {
         std::lock_guard<std::mutex> guard(cacheMutex_);
         userProfileCache_[username] = userProfile;
      }
      return userProfile;
   }

   EnvironmentVars environmentVarsForRVersion(const std::string& rVersion)
   {
      LOCK_MUTEX(mutex_)
      {
         return rVersions_[rVersion].environment();
      }
      END_LOCK_MUTEX

      // keep compiler happy
      return EnvironmentVars();
   }

   core::r_util::RVersion rVersion(const std::string& rVersion)
   {
      LOCK_MUTEX(mutex_)
      {
         return rVersions_[rVersion];
      }
      END_LOCK_MUTEX

      // keep compiler happy
      return core::r_util::RVersion();
   }

   std::vector<FilePath> rHomeDirs()
   {
      LOCK_MUTEX(mutex_)
      {
         return rHomeDirs_;
      }
      END_LOCK_MUTEX

      // keep compiler happy
      return std::vector<FilePath>();
   }

private:

   void addRVersion(const std::string& rVersion)
   {
      if (getServerBoolOption(kLauncherSessionsEnabled))
      {
         // job launcher session mode - we cannot verify the R version specified
         // on this server host because sessions run on remote hosts
         // merely record the location of this R version - all environment variable
         // detection will be done in the rserver-launcher process on the remote host
         // when the session is started
         return;
      }

      // add it if we don't already have it
      if (rVersions_.find(rVersion) == rVersions_.end())
      {  
         // record the directory if that's how it's specified
         // (we'll make these available to ServerRVersions)
         FilePath rHomeDir;

         // create a file path
         FilePath rFilePath(rVersion);

         // if it's a directory then look for a script at "bin/R"
         if (rFilePath.isDirectory())
         {
            // record for ServerRVersions
            rHomeDir = rFilePath;

            rFilePath = rFilePath.completeChildPath("bin/R");
            if (!rFilePath.exists())
            {
               LOG_WARNING_MESSAGE(
                 "Directory for R version specified however it does "
                 "not contain an R script at " + rFilePath.getAbsolutePath());
               return;
            }
         }

         // attempt to detect R environment
         std::string errMsg;
         core::r_util::RVersion ver;
         bool detected = r_environment::detectRVersion(rFilePath,
                                                       &ver,
                                                       &errMsg);
         if (detected)
         {
            rVersions_[rVersion] = ver;
            rHomeDirs_.push_back(ver.homeDir());
         }
         else
         {
            LOG_WARNING_MESSAGE(errMsg);
         }
      }
   }

   UserProfile profileFromNode(const ptree& node)
   {
      UserProfile userProfile;
      try
      {
         core::system::ProcessLimits& l = userProfile.limits;

         for(const ptree::value_type & child : node)
         {
            if (child.first == "r-version")
            {
               userProfile.rVersion = boost::algorithm::trim_copy(
                                                         child.second.data());
            }
            else if (child.first == "r-versions-multiple")
            {
               std::string value = child.second.data();
               bool multiVersion = boost::algorithm::trim_copy(value) == "1";
               userProfile.rVersionsMultiple = multiVersion;
            }
            else if (child.first == kLimitSessionOption)
            {
               userProfile.sessionLimit = child.second.get_value<int>();
            }
            else if (child.first == kTimeoutSessionOption)
            {
               userProfile.sessionTimeoutMinutes = child.second.get_value<int>();
            }
            else if (child.first == kTimeoutSessionKillOption)
            {
               userProfile.sessionTimeoutKillHours = child.second.get_value<std::string>();
            }
            else if (child.first == "cpu-affinity")
            {
               l.cpuAffinity = parseCpuAffinity(child.second.data());
            }
            else if (child.first == "nice")
            {
               l.priority = child.second.get_value<int>();
            }
            else if (child.first == "max-memory-mb")
            {
               l.memoryLimitBytes = child.second.get_value<RLimitType>()
                                     * 1024L * 1024L;
            }
            else if (child.first == "max-processes")
            {
               l.userProcessesLimit = child.second.get_value<RLimitType>();
            }
            else if (child.first == "max-open-files")
            {
               l.filesLimit = child.second.get_value<RLimitType>();
            }
            else if (child.first == kPositronEnforcedSettingsPathKey)
            {
               core::FilePath path(child.second.get_value<std::string>());
               userProfile.positronEnforcedSettingPath = path;

               auto it = positronEnforcedSettings_.find(path);
               if( it != positronEnforcedSettings_.end() )
               {
                  userProfile.positronEnforcedSettings = it->second;
               }
            }
            else
            {
               LOG_WARNING_MESSAGE(
                 "Unrecognized option in " + profileFile_ + ": " +
                 child.first + " = " + child.second.data());
            }
         }
      }
      catch(const ptree_error& e)
      {
         LOG_WARNING_MESSAGE("Invalid profile file data found: "+ std::string(e.what()));
      }

      return userProfile;
   }

private:
   boost::mutex mutex_;
   std::vector<FilePath> rHomeDirs_;
   typedef std::map<std::string,core::r_util::RVersion> RVersions;
   RVersions rVersions_;
   ptree profileTree_;
   std::string profileFile_;
   std::unordered_map<core::FilePath, boost::shared_ptr<core::json::Object>> positronEnforcedSettings_;
   std::mutex cacheMutex_;
   std::map<std::string,UserProfile> userProfileCache_;
};

// static user profiles singleton
UserProfiles& userProfiles()
{
   static UserProfiles instance;
   return instance;
}

void addArgToProfile(const std::string& argName,
                     const std::string& argValue,
                     core::r_util::SessionLaunchProfile* pProfile)
{
   bool appliedOption = false;
   for (size_t i = 0; i<pProfile->config.args.size(); i++)
   {
      core::system::Option* pOption = &(pProfile->config.args[i]);
      if (pOption->first == argName)
      {
         pOption->second = argValue;
         appliedOption = true;
         break;
      }
   }

   if (!appliedOption)
      pProfile->config.args.push_back(std::make_pair(argName, argValue));
}

void filterSessionLaunchProfile(core::r_util::SessionLaunchProfile* pProfile)
{
   // load R versions that were previously found by ServerRVersions
   // we need this to be able to override any environment variables
   // for versions specified in both the user profiles and the r versions file
   //
   // this is only done once for efficiency, as they do not change
   // while the server process is running
   static bool versionsInitialized = false;
   static std::vector<r_util::RVersion> versions;
   if (!versionsInitialized)
   {
      versions = server::r_versions::getCachedVersions();
      versionsInitialized = true;
   }

   // create a temporary profile to merge into
   UserProfile mergedProfile;
   mergedProfile.rVersion = "";
   mergedProfile.limits = pProfile->config.limits;

   // lookup the profile for this user and merge it
   UserProfile userProfile = userProfiles().profileForUser(
                                             pProfile->context.username);
   mergeProfile(userProfile, &mergedProfile);

   // set environment variables for r-version if we have one
   // (don't do this in development mode)
   if (!mergedProfile.rVersion.empty())
   {
      if (!getServerBoolOption(kLauncherSessionsEnabled))
      {
         // find the best matching R version
         r_util::RVersion profileRVersion = userProfiles().rVersion(mergedProfile.rVersion);
         r_util::RVersion correctedRVersion = r_util::selectVersion(profileRVersion.number(),
                                                                    profileRVersion.homeDir().getAbsolutePath(),
                                                                    profileRVersion.label(),
                                                                    versions);

         // get the environment variables for this R version
         EnvironmentVars vars = correctedRVersion.environment();

         // set all environment variables
         BOOST_FOREACH(EnvironmentVars::value_type var, vars)
         {
            core::system::setenv(&(pProfile->config.environment),
                                 var.first,
                                 var.second);
         }

         // mark this as the default R version (this will override
         // any value previously set in ServerSessionManager)
         core::r_util::RVersion rVersion
                              = userProfiles().rVersion(mergedProfile.rVersion);
         if (!rVersion.empty())
         {
            core::system::setenv(&(pProfile->config.environment),
                                 kRStudioDefaultRVersion,
                                 rVersion.number());
            core::system::setenv(&(pProfile->config.environment),
                                 kRStudioDefaultRVersionHome,
                                 rVersion.homeDir().getAbsolutePath());
         }
      }
      else
      {
         // since we cannot properly construct the R version environment variables here
         // (because the session will launch on a different machine), simply stamp the
         // version in an environment variable and let rserver-launcher figure it out
         core::system::setenv(&(pProfile->config.environment),
                              kLauncherProfileRVersion,
                              mergedProfile.rVersion);
      }
   }

   // override session-timeout-minutes if specified and we
   // aren't targeting the workspaces executable
   using namespace rstudio::session::workspaces;
   if (pProfile->context.scope != workspacesSessionScope() &&
       mergedProfile.sessionTimeoutMinutes != boost::none)
   {
      std::string arg("--" kTimeoutSessionOption);
      std::string value = safe_convert::numberToString(
                        mergedProfile.sessionTimeoutMinutes.get());

      addArgToProfile(arg, value, pProfile);
   }

   // override sesison-timeout-kill-minutes as above
   if (pProfile->context.scope != workspacesSessionScope() &&
       mergedProfile.sessionTimeoutKillHours != boost::none)
   {
      std::string arg("--" kTimeoutSessionKillOption);
      std::string value = mergedProfile.sessionTimeoutKillHours.get();

      addArgToProfile(arg, value, pProfile);
   }

   // set limits
   pProfile->config.limits = mergedProfile.limits;
}


} // anonymous namespace

std::vector<FilePath> rHomeDirs()
{
   return userProfiles().rHomeDirs();
}

r_util::RVersion defaultRVersion()
{
   return userProfiles().defaultRVersion();
}

UserProfile profileForUser(const std::string& username)
{
   return userProfiles().profileForUser(username);
}


Error initialize()
{
   // read the profiles
   Error error = userProfiles().readProfiles();
   if (error)
      return error;

   // add a launch profile filter
   sessionManager().addSessionLaunchProfileFilter(filterSessionLaunchProfile);

   return Success();
}

} // namespace user_profiles
} // namespace server
} // namespace rstudio
