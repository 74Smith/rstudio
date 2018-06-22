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

#include "UserProfiles.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

using namespace core;

#define kContainerImages              "container-images"
#define kDefaultContainerImage        "default-container-image"
#define kAllowUnknownImages           "allow-unknown-images"
#define kCpuLimit                     "max-cpus"
#define kMemoryLimit                  "max-mem-mb"
#define kConfFile                     "/etc/rstudio/spawner.kubernetes.conf"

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
                      kAllowUnknownImages, false,
                      kCpuLimit, 0.0,
                      kMemoryLimit, 0.0);
}

Error UserProfiles::load()
{
   FilePath confFile(kConfFile);

   // optionally load the profile - profiles are not required
   // as all options have sane defaults
   if (confFile.exists())
      return profile_.load(FilePath(kConfFile));

   return Success();
}

std::vector<std::string> UserProfiles::containerImages(const std::string& groupName,
                                                       const std::string& userName) const
{
   std::vector<std::string> images;

   std::string imagesStr;
   Error error = profile_.getParam(kContainerImages, &imagesStr,
                                   {{0, std::string()},
                                   {1, groupName},
                                   {2, userName}});
   if (error)
   {
      LOG_ERROR(error);
      return images;
   }

   boost::algorithm::split(images, imagesStr, boost::is_any_of(","));
   return images;
}

std::string UserProfiles::defaultContainerImage(const std::string& groupName,
                                                const std::string& userName) const
{
   std::string defaultImage;
   Error error = profile_.getParam(kDefaultContainerImage, &defaultImage,
                                   {{0, std::string()},
                                   {1, groupName},
                                   {2, userName}});
   if (error)
   {
      LOG_ERROR(error);
   }

   return defaultImage;
}

bool UserProfiles::allowUnknownImages(const std::string& groupName,
                                      const std::string& userName) const
{
   bool allowUnknownImages = false;
   Error error = profile_.getParam(kAllowUnknownImages, &allowUnknownImages,
                                   {{0, std::string()},
                                   {1, groupName},
                                   {2, userName}});
   if (error)
   {
      LOG_ERROR(error);
   }

   return allowUnknownImages;
}

double UserProfiles::cpuLimit(const std::string& groupName,
                              const std::string& userName) const
{
   double cpuLimit = 0.0;
   Error error = profile_.getParam(kCpuLimit, &cpuLimit,
                                   {{0, std::string()},
                                   {1, groupName},
                                   {2, userName}});
   if (error)
   {
      LOG_ERROR(error);
   }

   return cpuLimit;
}

double UserProfiles::memoryLimit(const std::string& groupName,
                                 const std::string& userName) const
{
   double memoryLimit = 0.0;
   Error error = profile_.getParam(kMemoryLimit, &memoryLimit,
                                   {{0, std::string()},
                                   {1, groupName},
                                   {2, userName}});
   if (error)
   {
      LOG_ERROR(error);
   }

   return memoryLimit;
}

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio
