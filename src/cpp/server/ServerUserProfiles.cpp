/*
 * ServerUserProfiles.cpp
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

#include "ServerUserProfiles.hpp"

#include <boost/foreach.hpp>
#include <boost/make_shared.hpp>
#include <boost/property_tree/ptree.hpp>
#include <boost/property_tree/ini_parser.hpp>
#include <boost/algorithm/string/trim.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/Error.hpp>
#include <core/Log.hpp>
#include <core/FilePath.hpp>
#include <core/Thread.hpp>
#include <core/system/Environment.hpp>
#include <core/system/PosixUser.hpp>

#include "ServerSessionManager.hpp"
#include "ServerREnvironment.hpp"

using namespace core;
using namespace boost::property_tree;

namespace server {
namespace user_profiles {

namespace {

typedef std::vector<std::pair<std::string,std::string> > EnvironmentVars;

struct UserProfile
{
   std::string rVersion;
   core::system::ProcessLimits limits;
};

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

   applyLimit(from.limits.priority, &(pTo->limits.priority));
   applyLimit(from.limits.niceLimit, &(pTo->limits.niceLimit));
   applyLimit(from.limits.memoryLimitBytes, &(pTo->limits.memoryLimitBytes));
   applyLimit(from.limits.stackLimitBytes, &(pTo->limits.stackLimitBytes));
   applyLimit(from.limits.userProcessesLimit, &(pTo->limits.userProcessesLimit));
   applyLimit(from.limits.cpuLimit, &(pTo->limits.cpuLimit));
   applyLimit(from.limits.filesLimit, &(pTo->limits.filesLimit));
}

class UserProfiles
{
public:
   UserProfiles() {}

   Error readProfiles()
   {
      using namespace boost::property_tree;
      LOCK_MUTEX(mutex_)
      {
         profileTree_.clear();

         std::string profileFile = "/etc/rstudio/profiles";
         if (FilePath::exists(profileFile))
         {
            try
            {
               ini_parser::read_ini(profileFile, profileTree_);
            }
            catch(const ini_parser_error& e)
            {
               LOG_ERROR_MESSAGE("Error reading profile file: " +
                                 std::string(e.what()));
            }
         }

         // discover any r versions (we do this now so we can perform during
         // process initialialization when we have privillege)
         BOOST_FOREACH(const ptree::value_type& child, profileTree_)
         {
            BOOST_FOREACH(const ptree::value_type val, child.second)
            {
               if (val.first == "r-version")
                  addRVersion(boost::algorithm::trim_copy(val.second.data()));
            }
         }
      }
      END_LOCK_MUTEX

      return Success();
   }

   UserProfile profileForUser(const std::string& username)
   {
      UserProfile userProfile;

      LOCK_MUTEX(mutex_)
      {
         // spin through tree and progressively merge profile info
         BOOST_FOREACH(const ptree::value_type& child, profileTree_)
         {
            // only look at subtrees
            if (child.second.size() == 0)
            {
               LOG_WARNING_MESSAGE(
                  "Option in /etc/rstudio/profiles located "
                  "outside of a section: " + child.first + " = " +
                  child.second.data());
               continue;
            }

            // get name
            std::string name = boost::algorithm::trim_copy(child.first);

            // get user
            core::system::user::User user;
            Error error = core::system::user::userFromUsername(username, &user);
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

      return userProfile;
   }

   EnvironmentVars environmentVarsForRVersion(const std::string& rVersion)
   {
      LOCK_MUTEX(mutex_)
      {
         return rEnvironments_[rVersion];
      }
      END_LOCK_MUTEX

      // keep compiler happy
      return EnvironmentVars();
   }

private:

   void addRVersion(const std::string& rVersion)
   {
      // add it if we don't already have it
      if (rEnvironments_.find(rVersion) == rEnvironments_.end())
      {
         // create a file path
         FilePath rFilePath(rVersion);


         // attempt to detect R environment
         std::string errMsg;
         EnvironmentVars vars;
         bool detected = r_environment::detectREnvironment(rFilePath,
                                                           &vars,
                                                           &errMsg);
         if (detected)
         {
            rEnvironments_[rVersion] = vars;
         }
         else
         {
            LOG_WARNING_MESSAGE(errMsg);
         }
      }
   }

   static UserProfile profileFromNode(const ptree& node)
   {
      UserProfile userProfile;
      try
      {
         core::system::ProcessLimits& l = userProfile.limits;

         BOOST_FOREACH(const ptree::value_type& child, node)
         {
            if (child.first == "r-version")
            {
               userProfile.rVersion = boost::algorithm::trim_copy(
                                                         child.second.data());
            }
            else if (child.first == "priority")
            {
               l.priority = child.second.get_value<int>();
            }
            else if (child.first == "max-memory-mb")
            {
               l.memoryLimitBytes = child.second.get_value<RLimitType>()
                                     * 1024 * 1024;
            }
            else if (child.first == "max-processes")
            {
               l.userProcessesLimit = child.second.get_value<RLimitType>();
            }
            else if (child.first == "max-open-files")
            {
               l.filesLimit = child.second.get_value<RLimitType>();
            }
            else
            {
               LOG_WARNING_MESSAGE(
                 "Unrecognized option in /etc/rstudio/profiles: " +
                 child.first + " = " + child.second.data());
            }
         }
      }
      catch(const ptree_error& e)
      {
         LOG_WARNING_MESSAGE("Invalid profile file data found: "+
                             std::string(e.what()));
      }

      return userProfile;
   }

private:
   boost::mutex mutex_;
   typedef std::map<std::string, EnvironmentVars> REnvironments;
   REnvironments rEnvironments_;
   ptree profileTree_;
};

void filterSessionLaunchProfile(boost::shared_ptr<UserProfiles> pUserProfiles,
                                core::r_util::SessionLaunchProfile* pProfile)
{
   // create a temporary profile to merge into
   UserProfile mergedProfile;
   mergedProfile.rVersion = "";
   mergedProfile.limits = pProfile->config.limits;

   // lookup the profile for this user and merge it
   UserProfile userProfile = pUserProfiles->profileForUser(pProfile->username);
   mergeProfile(userProfile, &mergedProfile);

   // set environment variables for r-version if we have one
   if (!mergedProfile.rVersion.empty())
   {
      // get the environment variables for this R version
      EnvironmentVars vars = pUserProfiles->environmentVarsForRVersion
                                                      (mergedProfile.rVersion);

      // set all environment variables
      BOOST_FOREACH(EnvironmentVars::value_type var, vars)
      {
         core::system::setenv(&(pProfile->config.environment),
                              var.first,
                              var.second);
      }
   }

   // set limits
   pProfile->config.limits = mergedProfile.limits;
}


} // anonymous namespace

Error initialize()
{
   // create a shared_ptr to the UserProfiles context
   boost::shared_ptr<UserProfiles> pUserProfiles(new UserProfiles());

   // read the profiles
   Error error = pUserProfiles->readProfiles();
   if (error)
      LOG_ERROR(error);

   // add a launch profile filter
   sessionManager().addSessionLaunchProfileFilter(
               boost::bind(filterSessionLaunchProfile, pUserProfiles, _1));

   return Success();
}
   
} // namespace user_profiles
} // namespace server

