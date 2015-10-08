/*
 * ProjectUsers.hpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#ifndef SESSION_PROJECT_USERS_HPP
#define SESSION_PROJECT_USERS_HPP

namespace rstudio {
namespace core {
   class Error;
}
}
 
namespace rstudio {
namespace session {
namespace modules { 
namespace project_users {


std::string computeUserColor();

bool isSentryFileLive(const core::FilePath& sentry);
core::FilePath lockFileFromSentry(const core::FilePath& sentry);

core::Error initialize();


} // namespace project_users
} // namespace modules
} // namespace session
} // namespace rstudio

#endif // SESSION_PROJECT_USERS_HPP

