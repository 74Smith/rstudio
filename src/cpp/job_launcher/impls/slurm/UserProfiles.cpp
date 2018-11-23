/*
* UserProfiles.cpp
*
* Copyright (C) 2018 by RStudio, Inc.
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

#include <boost/algorithm/string.hpp>
#include <boost/shared_ptr.hpp>

#include <core/FilePath.hpp>
#include <core/SafeConvert.hpp>

#include <launcher/Util.hpp>

#include "CommandUtils.hpp"
#include "Constants.hpp"
#include "UserProfiles.hpp"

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

UserProfiles::UserProfiles(core::system::AsioProcessSupervisor& supervisor) :
   supervisor_(supervisor)
{
   // base level - * (applies to all)
   // first override - @ (group name)
   // second override - (user name)
   profile_.addSections({{0, "*"},
                         {1, "@"},
                         {2, std::string()}});

   profile_.addParams(kCpuDefault, 0.0,
                      kMemoryDefault, 0.0,
                      kCpuLimit, 0.0,
                      kMemoryLimit, 0.0);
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

double UserProfiles::defaultCpu(const std::vector<group::Group> groups,
                                const std::string& userName) const
{
   if (userName == "*")
      return 0.0;

   double defaultCpu = 0.0;
   Error error = profile_.getParam(
      kCpuDefault,
      &defaultCpu,
      ConfigProfile::getLevels(groups, userName));
   if (error)
      LOG_ERROR(error);

   return defaultCpu;
}

void UserProfiles::defaultMemory(const std::vector<group::Group> groups,
                                 const std::string& userName,
                                 boost::function<void(double)> onResult)
{
   double defaultMemory = 0.0;
   if (userName != "*")
   {
      Error error = profile_.getParam(
         kMemoryDefault,
         &defaultMemory,
         ConfigProfile::getLevels(groups, userName));
      if (error)
         LOG_ERROR(error);
   }

   if (0.0 == defaultMemory)
      getSlurmConfigValue(kSlurmDefMemCmd, userName, onResult);
   else
      onResult(defaultMemory);
}

double UserProfiles::cpuLimit(const std::vector<group::Group> groups,
                              const std::string& userName) const
{
   if (userName == "*")
      return 0.0;

   double defaultCpu = 0.0;
   Error error = profile_.getParam(
      kCpuLimit,
      &defaultCpu,
      ConfigProfile::getLevels(groups, userName));
   if (error)
      LOG_ERROR(error);

   return defaultCpu;
}

void UserProfiles::memoryLimit(const std::vector<group::Group> groups,
                               const std::string& userName,
                               boost::function<void(double)> onResult) {
   double maxMemory = 0.0;
   if (userName != "*")
   {
      Error error = profile_.getParam(
         kMemoryLimit,
         &maxMemory,
         ConfigProfile::getLevels(groups, userName));
      if (error)
         LOG_ERROR(error);
   }

   if (0.0 == maxMemory)
      getSlurmConfigValue(kSlurmMaxMemCmd, userName, onResult);
   else
      onResult(maxMemory);
}

void UserProfiles::getSlurmConfigValue(const std::string& command,
                                       const std::string& userName,
                                       boost::function<void(double)> onResult)
{
   boost::shared_ptr<std::string> resultStr = boost::make_shared<std::string>();
   // We have to run these commands synchronously because there is no mechanism to delay the result.
   ProcessCallbacks callbacks;
   callbacks.onStderr = [](ProcessOperations&, std::string output)
   {
      util::debugLog([=]() { return output; });
   };

   callbacks.onStdout = [resultStr, command](ProcessOperations&, const std::string& output)
   {
      std::vector<std::string> lines;
      std::string trimmedOutput = output;
      boost::trim_if(trimmedOutput, boost::is_any_of("\n \t\f\r\v"));
      boost::split(lines, trimmedOutput, boost::is_any_of("\n="));
      if ((lines.size() > 2) || !resultStr->empty())
      {
         LOG_ERROR_MESSAGE(
            "Multiple values returned from command \"" +
            command +
            "\" when one value was expected. Values: "
            + output);
         resultStr->clear();
      }
      else if (lines.size() == 2)
      {
         *resultStr = lines[1];
         boost::trim(*resultStr);
      }
      else if (lines.size() != 0)
      {
         LOG_ERROR_MESSAGE(
            "Unexpected format returned from command \"" +
            command +
            "\". Response: "
            + output);
      }
   };

   callbacks.onExit = [resultStr, command, onResult](int exitStatus)
   {
      double result = 0.0;
      if (exitStatus != 0)
      {
         LOG_ERROR_MESSAGE(
            "Slurm command \"" +
            command +
            "\" return non-zero exit code: "
            + safe_convert::numberToString(exitStatus));
      }


      if ((!boost::iequals("UNLIMITED", *resultStr)) && (!resultStr->empty()))
         result = safe_convert::stringTo(*resultStr, 0.0);

      onResult(result);
   };

   Error error = command_utils::runCommandAsync(supervisor_, command, userName, callbacks);
   if (error)
      LOG_ERROR(error);
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
