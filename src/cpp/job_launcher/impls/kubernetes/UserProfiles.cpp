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

#include "UserProfiles.hpp"

#include <boost/algorithm/string.hpp>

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
#define kCpuRequestRatio              "cpu-request-ratio"
#define kMemoryRequestRatio           "memory-request-ratio"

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
                      kCpuRequestRatio, 1.0,
                      kMemoryRequestRatio, 1.0);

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

   profile_.addValidators(kCpuRequestRatio, ratioValidator, kMemoryRequestRatio, ratioValidator);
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

std::set<std::string> UserProfiles::containerImages(const std::vector<core::system::group::Group> groups,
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

std::string UserProfiles::defaultContainerImage(const std::vector<core::system::group::Group> groups,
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

bool UserProfiles::allowUnknownImages(const std::vector<core::system::group::Group> groups,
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
UserProfiles::placementConstraints(const std::vector<core::system::group::Group> groups,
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

double UserProfiles::defaultCpu(const std::vector<core::system::group::Group> groups,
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

double UserProfiles::defaultMemory(const std::vector<core::system::group::Group> groups,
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

double UserProfiles::cpuLimit(const std::vector<core::system::group::Group> groups,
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

double UserProfiles::memoryLimit(const std::vector<core::system::group::Group> groups,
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

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
