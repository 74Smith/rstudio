/*
 * UserProfiles.hpp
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

#ifndef LAUNCHER_IMPLS_SLURM_USER_PROFILES_HPP
#define LAUNCHER_IMPLS_SLURM_USER_PROFILES_HPP

#include <boost/function.hpp>

#include <core/ConfigProfile.hpp>
#include <core/Error.hpp>
#include <core/system/PosixGroup.hpp>
#include <core/system/PosixProcess.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

class UserProfiles
{
public:
   UserProfiles();
   virtual ~UserProfiles() {}

   core::Error load(const std::string& file);

   double defaultCpu(const std::vector<core::system::group::Group>& groups,
                     const std::string& userName) const;

   double defaultMemory(const std::vector<core::system::group::Group>& groups,
                        const std::string& userName) const;

   double cpuLimit(const std::vector<core::system::group::Group>& groups,
                   const std::string& userName) const;

   double memoryLimit(const std::vector<core::system::group::Group>& groups,
                      const std::string& userName) const;

   std::string defaultOutputDir(const std::vector<core::system::group::Group>& groups,
                                const std::string& userName) const;

private:
   core::ConfigProfile profile_;
};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
