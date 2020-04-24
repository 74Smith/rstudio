/*
 * ServerUserProfiles.hpp
 *
 * Copyright (C) 2009-12 by RStudio, PBC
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

#include <core/system/PosixSystem.hpp>

#include <core/r_util/RVersionsPosix.hpp>
#include <core/r_util/REnvironment.hpp>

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
   UserProfile()
      : rVersionsMultiple(boost::none),
        sessionTimeoutMinutes(boost::none)
   {
   }

   std::string rVersion;
   boost::optional<bool> rVersionsMultiple;
   boost::optional<int> sessionLimit;
   boost::optional<int> sessionTimeoutMinutes;
   boost::optional<std::string> sessionTimeoutKillHours;
   core::system::ProcessLimits limits;
};

int effectiveSessionLimit(const UserProfile& userProfile, int activationSessions);

core::r_util::RVersion defaultRVersion();

UserProfile profileForUser(const std::string& username);

core::Error initialize();

} // namespace user_profiles
} // namespace server
} // namespace rstudio

#endif // SERVER_USER_PROFILES_HPP

