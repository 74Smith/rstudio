/*
 * ServerUserProfiles.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#ifndef SERVER_USER_PROFILES_HPP
#define SERVER_USER_PROFILES_HPP

#include <string>

#include <boost/optional.hpp>
#include <boost/shared_ptr.hpp>

#include <core/system/PosixSystem.hpp>
#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/REnvironment.hpp>

#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace core {
   class Error;
}
}

namespace rstudio {
namespace server {
namespace user_profiles {
  

std::vector<core::FilePath> rHomeDirs();

struct UserProfile
{
   std::string rVersion;
   boost::optional<bool> rVersionsMultiple;
   boost::optional<int> sessionLimit;
   boost::optional<int> sessionTimeoutMinutes;
   boost::optional<std::string> sessionTimeoutKillHours;
   core::system::ProcessLimits limits;
   boost::optional<core::FilePath> positronEnforcedSettingPath;
   boost::shared_ptr<core::json::Object> positronEnforcedSettings; // nullptr if not set
};

core::r_util::RVersion defaultRVersion();

UserProfile profileForUser(const std::string& username);

core::Error initialize();

} // namespace user_profiles
} // namespace server
} // namespace rstudio

#endif // SERVER_USER_PROFILES_HPP

