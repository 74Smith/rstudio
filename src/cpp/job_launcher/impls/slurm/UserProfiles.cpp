/*
* UserProfiles.cpp
*
* Copyright (C) 2021 by RStudio, PBC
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

#include "UserProfiles.hpp"

#include <boost/algorithm/string.hpp>
#include <boost/shared_ptr.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/SafeConvert.hpp>

#include <impls/Util.hpp>

#include <launcher/Util.hpp>

#include "CommandUtils.hpp"
#include "Constants.hpp"
#include "Options.hpp"

using namespace rstudio::core;
using namespace rstudio::core::system;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

#define kCpuDefault                   "default-cpus"
#define kMemoryDefault                "default-mem-mb"
#define kCpuLimit                     "max-cpus"
#define kMemoryLimit                  "max-mem-mb"

#define kGpuDefault                   "default-gpus"
#define kGpuLimit                     "max-gpus"

UserProfiles::UserProfiles()
{
   // base level - * (applies to all)
   // first override - @ (group name)
   // second override - (user name)
   profile_.addSections({{0, "*"},
                         {1, "@"},
                         {2, std::string()}});

   std::string empty;
   profile_.addParams(kCpuDefault, 0.0,
                      kMemoryDefault, 0.0,
                      kCpuLimit, 0.0,
                      kMemoryLimit, 0.0);

   if (options().enableGpus())
   {
      const std::set<std::string>& gpuTypes = options().gpuTypes();
      if (gpuTypes.empty())
         profile_.addParams(kGpuDefault, 0.0, kGpuLimit, 0.0);

      for (const auto& gpuType: gpuTypes)
         profile_.addParams(kGpuDefault "-" + gpuType, 0.0, kGpuLimit "-" + gpuType, 0.0);
   }
}

Error UserProfiles::load(const std::string& file)
{
   FilePath confFile(file);

   // optionally load the profile - profiles are not required
   // as all options have sane defaults
   if (confFile.exists())
      return profile_.load(confFile);

   return Success();
}

double UserProfiles::defaultCpu(const core::system::User& user) const
{
   std::vector<std::string> groups = getUserGroups(profile_, user);

   double defaultCpu = 0.0;
   Error error = profile_.getParam(
      kCpuDefault,
      &defaultCpu,
      createUserProfileLevels(groups, user.getUsername()));
   if (error)
      LOG_ERROR(error);

   return defaultCpu;
}

double UserProfiles::defaultGpu(const core::system::User& user, const std::string& type) const
{
   if (!options().enableGpus())
      return -1.0;

   const std::set<std::string>& gpuTypes = options().gpuTypes();
   if (!type.empty() && (gpuTypes.find(type) == gpuTypes.end()))
   {
      log::logDebugMessage("Unexpected GPU Type (" + type + ") requested for user " + user.getUsername());
      return -1.0;
   }

   double defaultGpus = -1.0;
   std::vector<std::string> groups = getUserGroups(profile_, user);
   if (!type.empty())
   {
      Error error = profile_.getParam(
         kGpuDefault "-" + type,
         &defaultGpus,
         createUserProfileLevels(groups, user.getUsername()));
      if (error)
         LOG_ERROR(error);
   }
   else
   {
      Error error = profile_.getParam(
         kGpuDefault,
         &defaultGpus,
         createUserProfileLevels(groups, user.getUsername()));
      if (error)
         LOG_ERROR(error);
   }
   
   return defaultGpus;
}


double UserProfiles::defaultMemory(const core::system::User& user) const
{
   std::vector<std::string> groups = getUserGroups(profile_, user);

   double defaultMemory = 0.0;
   Error error = profile_.getParam(
      kMemoryDefault,
      &defaultMemory,
      createUserProfileLevels(groups, user.getUsername()));
   if (error)
      LOG_ERROR(error);

   return defaultMemory;
}

bool UserProfiles::disableCpuLimit(const core::system::User& user) const
{
   return cpuLimit(user) < 0.0;
}

bool UserProfiles::disableMemLimit(const core::system::User& user) const
{
   return memoryLimit(user) < 0.0;
}

double UserProfiles::cpuLimit(const core::system::User& user) const
{
   std::vector<std::string> groups = getUserGroups(profile_, user);

   double defaultCpu = 0.0;
   Error error = profile_.getParam(
      kCpuLimit,
      &defaultCpu,
      createUserProfileLevels(groups, user.getUsername()));
   if (error)
      LOG_ERROR(error);

   return defaultCpu;
}

double UserProfiles::gpuLimit(const core::system::User& user, const std::string& type) const
{
   if (!options().enableGpus())
      return 0.0;

   const std::set<std::string>& gpuTypes = options().gpuTypes();
   if (!type.empty() && (gpuTypes.find(type) == gpuTypes.end()))
   {
      log::logDebugMessage("Unexpected GPU Type (" + type + ") requested for user " + user.getUsername());
      return 0.0;
   }

   double maxGpus = 0.0;
   std::vector<std::string> groups = getUserGroups(profile_, user);
   if (!type.empty())
   {
      Error error = profile_.getParam(
         kGpuLimit "-" + type,
         &maxGpus,
         createUserProfileLevels(groups, user.getUsername()));
      if (error)
         LOG_ERROR(error);
   }
   else
   {
      Error error = profile_.getParam(
         kGpuLimit,
         &maxGpus,
         createUserProfileLevels(groups, user.getUsername()));
      if (error)
         LOG_ERROR(error);
   }
   
   return maxGpus;
}

double UserProfiles::memoryLimit(const core::system::User& user) const
{
   std::vector<std::string> groups = getUserGroups(profile_, user);

   double maxMemory = 0.0;
   Error error = profile_.getParam(
      kMemoryLimit,
      &maxMemory,
      createUserProfileLevels(groups, user.getUsername()));
   if (error)
      LOG_ERROR(error);

   return maxMemory;
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
