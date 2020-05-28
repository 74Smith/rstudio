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
#include <boost/regex.hpp>

#include <core/FileSerializer.hpp>
#include <core/Log.hpp>
#include <shared_core/SafeConvert.hpp>

#include <impls/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace core;

#define kContainerImages              "container-images"
#define kDefaultContainerImage        "default-container-image"
#define kAllowUnknownImages           "allow-unknown-images"
#define kPlacementConstraints         "placement-constraints"
#define kCpuDefault                   "default-cpus"
#define kMemoryDefault                "default-mem-mb"
#define kCpuLimit                     "max-cpus"
#define kMemoryLimit                  "max-mem-mb"
#define kJobJsonOverrides             "job-json-overrides"
#define kCpuRequestRatio              "cpu-request-ratio"
#define kMemoryRequestRatio           "memory-request-ratio"
#define kNvidiaGpuDefault             "default-nvidia-gpus"
#define kNvidiaGpuLimit               "max-nvidia-gpus"
#define kAmdGpuDefault                "default-amd-gpus"
#define kAmdGpuLimit                  "max-amd-gpus"

namespace {

Error parseJobJsonOverrides(const std::string& overridesStr,
                            std::vector<std::pair<std::string, json::Value>>* pOverrides)
{
   if (overridesStr.empty())
      return Success();

   size_t strPos = 0;
   while (strPos < overridesStr.size() - 1)
   {
      // ensure first character is a starting " to enclose JSON path
      if (overridesStr.size() <= strPos || overridesStr.at(strPos) != '"')
      {
         Error error(boost::system::errc::invalid_argument,
                     "Could not find begining \" for JSON path",
                     ERROR_LOCATION);
         error.addProperty("pos", strPos);
         return error;
      }

      // search for closing "
      size_t pos = overridesStr.find('"', strPos + 1);
      if (pos == std::string::npos)
      {
         Error error(boost::system::errc::invalid_argument,
                     "Could not find closing \" for JSON path",
                     ERROR_LOCATION);
         error.addProperty("pos", strPos);
         return error;
      }

      // form the json path from within the start and ending ", (non-inclusive)
      std::string jsonPath = overridesStr.substr(strPos + 1, pos - strPos - 1);

      // ensure that the next character is a colon
      if (overridesStr.size() <= ++pos || overridesStr.at(pos) != ':')
      {
         Error error(boost::system::errc::invalid_argument,
                     "Could not find colon delimiter between JSON path and value",
                     ERROR_LOCATION);
         error.addProperty("pos", pos);
         return error;
      }
      ++pos;

      // ensure the next character is a starting "
      if (overridesStr.size() <= pos || overridesStr.at(pos) != '"')
      {
         Error error(boost::system::errc::invalid_argument,
                     "Could not find beginning \" for JSON value",
                     ERROR_LOCATION);
         error.addProperty("pos", pos);
         return error;
      }
      ++pos;

      // get the enclosed json value file by skipping to the next unescaped "
      boost::regex re("[^\\\\]\"");
      boost::match_results<const char*> results;
      if (!boost::regex_search(overridesStr.c_str() + pos, results, re))
      {
         Error error(boost::system::errc::invalid_argument,
                     "Could not find closing \" for JSON value file path",
                     ERROR_LOCATION);
         error.addProperty("pos", pos);
         return error;
      }

      std::string jsonValue = overridesStr.substr(pos, results.position() + 1);

      // check to ensure the file exists, and that its contents are valid
      FilePath jsonValueFile(jsonValue);
      if (!jsonValueFile.exists())
      {
         Error error(boost::system::errc::no_such_file_or_directory,
                     "Could not load JSON value file " + jsonValue,
                     ERROR_LOCATION);
         error.addProperty("pos", pos);
         return error;
      }

      std::string fileContents;
      Error error = readStringFromFile(jsonValueFile, &fileContents);
      if (error)
      {
         error.addProperty("description", "Could not read JSON value file " + jsonValue);
         return error;
      }

      json::Value val;
      error = val.parse(fileContents);
      if (error)
      {
         error.addProperty("description", "JSON value file contains invalid JSON");
         return error;
      }

      pOverrides->push_back({jsonPath, val});

      // skip to next character
      pos = pos + results.position() + 2;

      // ensure this is the end of the string or a , delimiter
      if (overridesStr.size() > pos && overridesStr.at(pos) != ',')
      {
         Error error(boost::system::errc::invalid_argument,
                     "Could not find delimiting , character",
                     ERROR_LOCATION);
         error.addProperty("pos", pos);
         return error;
      }

      strPos = ++pos;
   }

   return Success();
}

} // anonymous namespace

UserProfiles::UserProfiles()
{
   // base level - * (applies to all)
   // first override - @ (group name)
   // second override - (user name)
   profile_.addSections({{0, "*"},
                        {1, "@"},
                        {2, std::string()}});

   profile_.addParams(kContainerImages, std::string(),
                      kDefaultContainerImage, std::string(),
                      kAllowUnknownImages, true,
                      kPlacementConstraints, std::string(),
                      kCpuDefault, 0.0,
                      kMemoryDefault, 0.0,
                      kCpuLimit, 0.0,
                      kMemoryLimit, 0.0,
                      kJobJsonOverrides, std::string(),
                      kCpuRequestRatio, 1.0,
                      kMemoryRequestRatio, 1.0,
                      kNvidiaGpuDefault, 0,
                      kNvidiaGpuLimit, 0,
                      kAmdGpuDefault, 0,
                      kAmdGpuLimit, 0);

   profile_.addValidators(kPlacementConstraints,
    [](const std::string& placementStr, std::string* pErrorStr)
    {
       std::vector<PlacementConstraint> placementConstraints;
       Error error = PlacementConstraint::arrayFromStr(placementStr, &placementConstraints);
       if (error)
       {
          LOG_ERROR(error);
          *pErrorStr = "Placement constraints must be in the form key1[:value1],key2[:value2],... "
                       "where missing values represent a constraint with an open-ended value.";
          return false;
       }

       return true;
    });

   profile_.addValidators(kJobJsonOverrides,
    [](const std::string& overridesStr, std::string* pErrorStr)
    {
       std::vector<std::pair<std::string, json::Value>> overrides;
       Error error = parseJobJsonOverrides(overridesStr, &overrides);
       if (error)
       {
          LOG_ERROR(error);
          *pErrorStr = "Job JSON overrides must be in the form \"{json path}\":\"{json value}\","
                       "\"{json path 2}\":\"{json value 2}\",... See docs for more info";
          return false;
       }

       return true;
    });
   
   auto ratioValidator = [](const std::string& ratioStr, std::string* pErrorStr)
   {
      boost::optional<double> ratio = safe_convert::stringTo<double>(ratioStr);
      if (!ratio.has_value() || ratio.get() <= 0.0 || ratio.get() > 1.0)
      {
         *pErrorStr = "Specified request ratio " + ratioStr + " is not a valid double in the range (0.0, 1.0]";
         return false;
      }

      return true;
   };

   auto gpuValidator = [](const std::string& value, std::string* pErrorStr)
   {
      // check to make sure that the value is a whole number
      // Kubernetes does not support fractional GPU resources
      boost::optional<int> val = safe_convert::stringTo<int>(value);
      if (!val.has_value())
      {
         *pErrorStr = "GPU values may only be whole/integer numbers";
         return false;
      }

      return true;
   };

   profile_.addValidators(kCpuRequestRatio, ratioValidator, kMemoryRequestRatio, ratioValidator);
   profile_.addValidators(kNvidiaGpuDefault, gpuValidator, kNvidiaGpuLimit, gpuValidator,
                          kAmdGpuDefault, gpuValidator, kAmdGpuLimit, gpuValidator);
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

std::set<std::string> UserProfiles::containerImages(const std::vector<core::system::group::Group>& groups,
                                                    const std::string& userName) const
{
   std::set<std::string> imagesSet;

   std::string imagesStr;
   Error error = profile_.getParam(
      kContainerImages,
      &imagesStr,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
      return imagesSet;
   }

   if (imagesStr.empty())
      return imagesSet;

   std::vector<std::string> images;
   boost::algorithm::split(images, imagesStr, boost::is_any_of(","));

   std::copy(images.begin(), images.end(), std::inserter(imagesSet, imagesSet.begin()));
   return imagesSet;
}

std::string UserProfiles::defaultContainerImage(const std::vector<core::system::group::Group>& groups,
                                                const std::string& userName) const
{
   std::string defaultImage;
   Error error = profile_.getParam(
      kDefaultContainerImage,
      &defaultImage,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return defaultImage;
}

bool UserProfiles::allowUnknownImages(const std::vector<core::system::group::Group>& groups,
                                      const std::string& userName) const
{
   bool allowUnknownImages = false;
   Error error = profile_.getParam(
      kAllowUnknownImages,
      &allowUnknownImages,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return allowUnknownImages;
}

std::set<PlacementConstraint>
UserProfiles::placementConstraints(const std::vector<core::system::group::Group>& groups,
                                   const std::string& userName) const
{
   std::string placementConstraintsStr;
   Error error = profile_.getParam(
      kPlacementConstraints,
      &placementConstraintsStr,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
      return std::set<PlacementConstraint>();
   }

   std::vector<PlacementConstraint> placementConstraints;
   error = PlacementConstraint::arrayFromStr(placementConstraintsStr, &placementConstraints);
   if (error)
   {
      LOG_ERROR(error);
   }

   std::set<PlacementConstraint> placementConstraintsSet(placementConstraints.begin(),
                                                         placementConstraints.end());
   return placementConstraintsSet;
}

double UserProfiles::defaultCpu(const std::vector<core::system::group::Group>& groups,
                                const std::string& userName) const
{
   double defaultCpu = 0.0;
   Error error = profile_.getParam(
      kCpuDefault,
      &defaultCpu,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return defaultCpu;
}

double UserProfiles::defaultMemory(const std::vector<core::system::group::Group>& groups,
                                   const std::string& userName) const
{
   double defaultMemory = 0.0;
   Error error = profile_.getParam(
      kMemoryDefault,
      &defaultMemory,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return defaultMemory;
}

double UserProfiles::cpuLimit(const std::vector<core::system::group::Group>& groups,
                              const std::string& userName) const
{
   double cpuLimit = 0.0;
   Error error = profile_.getParam(
      kCpuLimit,
      &cpuLimit,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return cpuLimit;
}

double UserProfiles::memoryLimit(const std::vector<core::system::group::Group>& groups,
                                 const std::string& userName) const
{
   double memoryLimit = 0.0;
   Error error = profile_.getParam(
      kMemoryLimit,
      &memoryLimit,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return memoryLimit;
}

std::vector<std::pair<std::string, json::Value>>
UserProfiles::jobJsonOverrides(const std::vector<system::group::Group>& groups,
                               const std::string& userName) const
{
   std::vector<std::pair<std::string, json::Value>> overrides;
   std::string overridesStr;

   Error error = profile_.getParam(
      kJobJsonOverrides,
      &overridesStr,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   error = parseJobJsonOverrides(overridesStr, &overrides);
   if (error)
   {
      LOG_ERROR(error);
   }

   return overrides;
}

double UserProfiles::cpuRequestRatio(const std::vector<core::system::group::Group> groups,
                                     const std::string& userName) const
{
   double cpuRequestRatio = 1.0;
   Error error = profile_.getParam(
      kCpuRequestRatio,
      &cpuRequestRatio,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return cpuRequestRatio;
}

double UserProfiles::memoryRequestRatio(const std::vector<core::system::group::Group> groups,
                                        const std::string& userName) const
{
   double memoryRequestRatio = 1.0;
   Error error = profile_.getParam(
      kMemoryRequestRatio,
      &memoryRequestRatio,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return memoryRequestRatio;
}

int UserProfiles::nvidiaGpuLimit(const std::vector<system::group::Group>& groups,
                                 const std::string& userName) const
{
   int limit = 0;
   Error error = profile_.getParam(
      kNvidiaGpuLimit,
      &limit,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return limit;
}

int UserProfiles::amdGpuLimit(const std::vector<system::group::Group>& groups,
                              const std::string& userName) const
{
   int limit = 0;
   Error error = profile_.getParam(
      kAmdGpuLimit,
      &limit,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return limit;
}

int UserProfiles::defaultNvidiaGpu(const std::vector<system::group::Group>& groups,
                                   const std::string& userName) const
{
   int limit = 0;
   Error error = profile_.getParam(
      kNvidiaGpuDefault,
      &limit,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return limit;
}

int UserProfiles::defaultAmdGpu(const std::vector<system::group::Group>& groups,
                                const std::string& userName) const
{
   int limit = 0;
   Error error = profile_.getParam(
      kAmdGpuDefault,
      &limit,
      createUserProfileLevels(groups, userName));
   if (error)
   {
      LOG_ERROR(error);
   }

   return limit;
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
