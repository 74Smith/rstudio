/*
* UserProfiles.cpp
*
* Copyright (C) 2020 by RStudio, PBC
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
#define kDefaultOutputDir             "default-output-dir"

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
                      kMemoryLimit, 0.0,
                      kDefaultOutputDir, empty);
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
