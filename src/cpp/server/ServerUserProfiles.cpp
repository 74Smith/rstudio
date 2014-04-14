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

#include <core/Error.hpp>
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
   core::system::ProcessConfig processConfig;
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

   // process priority (nice)
   applyLimit(from.processConfig.priority,
              &(pTo->processConfig.priority));

   // changes to nice value
   applyLimit(from.processConfig.niceLimit,
              &(pTo->processConfig.niceLimit));

   // memory
   applyLimit(from.processConfig.memoryLimitBytes,
              &(pTo->processConfig.memoryLimitBytes));

   // stack size
   applyLimit(from.processConfig.stackLimitBytes,
              &(pTo->processConfig.stackLimitBytes));

   // user processes
   applyLimit(from.processConfig.userProcessesLimit,
              &(pTo->processConfig.userProcessesLimit));

   // cpu time
   applyLimit(from.processConfig.cpuLimit,
              &(pTo->processConfig.cpuLimit));
}

UserProfile profileForUser(const std::string& username)
{
   UserProfile userProfile;
   userProfile.environment = server::r_environment::variables();
   return userProfile;
}

void filterSessionLaunchProfile(core::r_util::SessionLaunchProfile* pProfile)
{
   // lookup the profile for the this user
   UserProfile userProfile = profileForUser(pProfile->username);

   // set all environment variables
   BOOST_FOREACH(EnvironmentVars::value_type var, userProfile.environment)
   {
      core::system::setenv(&(pProfile->config.environment),
                           var.first,
                           var.second);
   }

   // process priority (nice)
   applyLimit(userProfile.processConfig.priority,
              &(pProfile->config.priority));

   // changes to nice value
   applyLimit(userProfile.processConfig.niceLimit,
              &(pProfile->config.niceLimit));

   // memory
   applyLimit(userProfile.processConfig.memoryLimitBytes,
              &(pProfile->config.memoryLimitBytes));

   // stack size
   applyLimit(userProfile.processConfig.stackLimitBytes,
              &(pProfile->config.stackLimitBytes));

   // user processes
   applyLimit(userProfile.processConfig.userProcessesLimit,
              &(pProfile->config.userProcessesLimit));

   // cpu time
   applyLimit(userProfile.processConfig.cpuLimit,
              &(pProfile->config.cpuLimit));
}


} // anonymous namespace

Error initialize()
{
   // read the profiles


   // add a launch profile filter
   sessionManager().addSessionLaunchProfileFilter(filterSessionLaunchProfile);

   return Success();
}
   
} // namespace user_profiles
} // namespace server

