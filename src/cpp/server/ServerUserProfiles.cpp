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

#include <core/Error.hpp>
#include <core/Thread.hpp>
#include <core/system/Environment.hpp>

#include "ServerSessionManager.hpp"
#include "ServerREnvironment.hpp"

using namespace core;

namespace server {
namespace user_profiles {

namespace {

typedef std::vector<std::pair<std::string,std::string> > EnvironmentVars;

struct UserProfile
{
   EnvironmentVars environment;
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
   // set all environment variables
   BOOST_FOREACH(EnvironmentVars::value_type var, from.environment)
   {
      core::system::setenv(&(pTo->environment),
                           var.first,
                           var.second);
   }

   applyLimit(from.limits.priority, &(pTo->limits.priority));
   applyLimit(from.limits.niceLimit, &(pTo->limits.niceLimit));
   applyLimit(from.limits.memoryLimitBytes, &(pTo->limits.memoryLimitBytes));
   applyLimit(from.limits.stackLimitBytes, &(pTo->limits.stackLimitBytes));
   applyLimit(from.limits.userProcessesLimit, &(pTo->limits.userProcessesLimit));
   applyLimit(from.limits.cpuLimit, &(pTo->limits.cpuLimit));
}

class UserProfiles
{
public:
   UserProfiles() {}

   Error readProfiles()
   {
      LOCK_MUTEX(mutex_)
      {

      }
      END_LOCK_MUTEX

      return Success();
   }

   UserProfile profileForUser(const std::string& username)
   {
      UserProfile userProfile;

      LOCK_MUTEX(mutex_)
      {
         // match environment from lookup table cached during initialization
         REnvironments::const_iterator it = rEnvironments_.find(username);
         if (it != rEnvironments_.end())
            userProfile.environment = it->second;


         userProfile.limits.userProcessesLimit = 1042;
      }
      END_LOCK_MUTEX

      return userProfile;
   }

private:
   boost::mutex mutex_;
   typedef std::map<std::string, EnvironmentVars> REnvironments;
   REnvironments rEnvironments_;
   boost::property_tree::ptree profileData_;
};

void filterSessionLaunchProfile(boost::shared_ptr<UserProfiles> pUserProfiles,
                                core::r_util::SessionLaunchProfile* pProfile)
{
   // create a temporary profile to merge into
   UserProfile mergedProfile;
   mergedProfile.environment = pProfile->config.environment;
   mergedProfile.limits = pProfile->config.limits;

   // lookup the profile for the this user and merge it
   UserProfile userProfile = pUserProfiles->profileForUser(pProfile->username);
   mergeProfile(userProfile, &mergedProfile);

   // set back into main profile
   pProfile->config.environment = mergedProfile.environment;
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

