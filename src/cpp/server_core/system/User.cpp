/*
 * User.cpp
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

#include <server_core/system/User.hpp>

#include <cstring>
#include <memory>

#ifndef __APPLE__
#include <pwd.h>
#endif

namespace rstudio {
namespace server_core {
namespace system {
namespace user {

using namespace core;

#ifndef __APPLE__
namespace {

} // anonymous namespace


namespace tests {
Error deleteUser(uint32_t uid) {
   return systemError(boost::system::errc::not_supported, "deleteGroup not supported on this platform", ERROR_LOCATION);
}

Error deleteGroup(uint32_t gid) {
   return systemError(boost::system::errc::not_supported, "deleteGroup not supported on this platform", ERROR_LOCATION);
}
}

Error createUser(const std::string& username,
                 uint32_t uid,
                 uint32_t gid,
                 const std::string& homeDir,
                 const std::string& shell,
                 bool overrideExisting)
{
   Error error = Success();
   struct passwd* pwd = getpwent();
   struct passwd newUserPwd;

   pwd = getpwnam(username.c_str());
   if (pwd != nullptr)
   {
      if (!overrideExisting)
         return systemError(boost::system::errc::file_exists, "User already exists: " + username, ERROR_LOCATION);

      // TODO: delete the user here.
   }

   newUserPwd.pw_name = const_cast<char*>(username.c_str());
   newUserPwd.pw_uid = uid;
   newUserPwd.pw_gid = gid;
   newUserPwd.pw_dir = const_cast<char*>(homeDir.c_str());
   newUserPwd.pw_gecos = const_cast<char*>(username.c_str());
   newUserPwd.pw_shell = const_cast<char*>(shell.c_str());

   FILE* pPwdFile = fopen("/etc/passwd", "a");
   if (pPwdFile == nullptr)
      return systemError(boost::system::errc::no_such_file_or_directory, "Failed to open /etc/passwd", ERROR_LOCATION);
   
   if (putpwent(&newUserPwd, pPwdFile) != 0)
   {
      int localErrno = errno;
      error = systemError(
         boost::system::errc::io_error,
         "Failed to write to /etc/passwd with error: (" +
            std::to_string(localErrno) +
            ") " +
            strerror(localErrno),
         ERROR_LOCATION);
   }


   fclose(pPwdFile);
   return error;
}

/** Create a unix group with the specified group id */
Error createGroup(const std::string& groupname,
                  const uint32_t gid)
{
   return systemError(boost::system::errc::not_supported, "createGroup not supported on this platform", ERROR_LOCATION);
}

Error addUserToGroup(const std::string &username,
                     const uint32_t gid)
{

   return systemError(boost::system::errc::not_supported, "createGroup not supported on this platform", ERROR_LOCATION);
}

#endif //!__APPLE__

} // namespace user
} // namespace system
} // namespace server_core
} // namespace rstudio
