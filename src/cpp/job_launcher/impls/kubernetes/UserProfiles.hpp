/*
 * UserProfiles.hpp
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

#ifndef LAUNCHER_IMPLS_KUBERNETES_USER_PROFILES_HPP
#define LAUNCHER_IMPLS_KUBERNETES_USER_PROFILES_HPP

#include <set>
#include <string>

#include <boost/utility.hpp>

#include <core/ConfigProfile.hpp>
#include <shared_core/FilePath.hpp>
#include <shared_core/json/Json.hpp>
#include <core/system/PosixGroup.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

#define kNvidiaGpuResourceType        "NVIDIA GPUs"
#define kAmdGpuResourceType           "AMD GPUs"

class UserProfiles
{
public:
   UserProfiles();
   virtual ~UserProfiles() {}

   core::Error load(const std::string& file);

   std::set<std::string> containerImages(const core::system::User& user) const;

   std::string defaultContainerImage(const core::system::User& user) const;

   bool allowUnknownImages(const core::system::User& user) const;

   std::set<PlacementConstraint> placementConstraints(const core::system::User& user) const;

   double defaultCpu(const core::system::User& user) const;

   double defaultMemory(const core::system::User& user) const;

   double cpuLimit(const core::system::User& user) const;

   double memoryLimit(const core::system::User& user) const;

   int defaultNvidiaGpu(const core::system::User& user) const;

   int defaultAmdGpu(const core::system::User& user) const;

   int nvidiaGpuLimit(const core::system::User& user) const;

   int amdGpuLimit(const core::system::User& user) const;

   std::vector<std::pair<std::string, core::json::Value>>
   jobJsonOverrides(const core::system::User& user) const;

   double cpuRequestRatio(const core::system::User& user) const;

   double memoryRequestRatio(const core::system::User& user) const;

private:
   core::ConfigProfile profile_;
};

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_KUBERNETES_USER_PROFILES_HPP


