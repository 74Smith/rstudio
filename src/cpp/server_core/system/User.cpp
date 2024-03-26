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
#include <grp.h>
#endif

namespace rstudio {
namespace server_core {
namespace system {
namespace user {

using namespace core;

#ifndef __APPLE__
namespace {

} // anonymous namespace


Error createUser(const std::string& username,
                 uint32_t uid,
                 uint32_t gid,
                 const std::string& homeDir,
                 const std::string& shell)
{
   Error error = Success();
   struct passwd* pwd = getpwent();
   struct passwd newUserPwd;

   pwd = getpwnam(username.c_str());
   if (pwd != nullptr)
      return systemError(boost::system::errc::file_exists, "User already exists: " + username, ERROR_LOCATION);

   error = createGroup(username, gid);
   if (error)
      return error;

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
   static const char pwd = 'x';
   Error error = Success();

   struct group* grp = getgrent();
   struct group newGroup;

   grp = getgrnam(groupname.c_str());
   if (grp != nullptr)
      return systemError(boost::system::errc::file_exists, "Group already exists: " + groupname, ERROR_LOCATION);
   
   grp = getgrgid(gid);
   if (grp != nullptr)
      return systemError(boost::system::errc::file_exists, "Group already exists with gid: " + std::to_string(gid), ERROR_LOCATION);

   newGroup.gr_name = const_cast<char*>(groupname.c_str());
   newGroup.gr_passwd = const_cast<char*>(&pwd);
   newGroup.gr_gid = gid;
   newGroup.gr_mem = nullptr;

   FILE* pGroupFile = fopen("/etc/group", "a");
   if (pGroupFile == nullptr)
      return systemError(boost::system::errc::no_such_file_or_directory, "Failed to open /etc/group", ERROR_LOCATION);

   if (putgrent(&newGroup, pGroupFile) != 0)
   {
      int localErrno = errno;
      error = systemError(
         boost::system::errc::io_error,
         "Failed to write to /etc/group with error: (" +
            std::to_string(localErrno) +
            ") " +
            strerror(localErrno),
         ERROR_LOCATION);
   }

   fclose(pGroupFile);
   return error;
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
