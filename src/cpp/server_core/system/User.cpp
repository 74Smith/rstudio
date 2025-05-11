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

#include <core/FileUtils.hpp>
#include <core/Log.hpp>
#include <shared_core/FilePath.hpp>

#include <boost/algorithm/string_regex.hpp>
#include <boost/regex.hpp>

#include <cstring>
#include <memory>

#ifndef __APPLE__
#include <pwd.h>
#include <shadow.h>
#include <grp.h>
#include <crypt.h>
#include <shared_core/system/Crypto.hpp>
#endif

using namespace rstudio::core;

namespace rstudio {
namespace server_core {
namespace system {
namespace user {

using namespace core;

#ifndef __APPLE__
namespace {

} // anonymous namespace


// Creates a user by appending an entry the /etc/passwd file. If a password is provided,
// adds an entry to /etc/shadow as well. Requires root privileges.
// Designed to be used as part of the init for a docker container or other confined system where the user does not
// exist and where this is only called by one thread at a time.
Error createUser(const std::string& username,
                 uint32_t uid,
                 uint32_t gid,
                 const std::string& homeDir,
                 const std::string& shell,
                 const std::string& passwd)
{
   Error error = Success();
   struct passwd* pwd = getpwent();
   struct passwd newUserPwd;

   pwd = getpwnam(username.c_str());
   if (pwd != nullptr)
   {
      // Previous uses of this api require that it succeed when the user already exists (overrideExisting=true was the only usage)
      if (pwd->pw_uid == uid && pwd->pw_gid == gid)
      {
         if (homeDir != pwd->pw_dir)
            LOG_WARNING_MESSAGE("Warning - createUser found existing matching user with different home dir. Using: " + std::string(pwd->pw_dir) + " and ignoring supplied homedir: " + homeDir);
         if (shell != pwd->pw_shell)
            LOG_WARNING_MESSAGE("Warning - createUser found existing matching user with different shell. Using: " + std::string(pwd->pw_shell) + " and ignoring supplied shell: " + shell);
         return Success();
      }
      else
         return systemError(boost::system::errc::file_exists, "User already exists with different uid or gid: " + username, ERROR_LOCATION);
   }

   // This error happens sometimes in container environments. We might not need any default group or maybe it's already there? Treating this as a debug
   // because it happens in the test container.
   Error groupError = createGroup(username, gid);
   if (groupError) {
      LOG_DEBUG_MESSAGE("Unable to create user's default group: " + error.asString());
   }

   newUserPwd.pw_name = const_cast<char*>(username.c_str());
   newUserPwd.pw_uid = uid;
   newUserPwd.pw_gid = gid;
   newUserPwd.pw_dir = const_cast<char*>(homeDir.c_str());
   newUserPwd.pw_gecos = const_cast<char*>(username.c_str());
   newUserPwd.pw_shell = const_cast<char*>(shell.c_str());
   newUserPwd.pw_passwd = const_cast<char*>(passwd.empty() ? "*" : "x");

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
            strerror(localErrno) + " user: " + username + " uid: " + std::to_string(uid) + " gid: " + std::to_string(gid),
         ERROR_LOCATION);
   }

   fclose(pPwdFile);

   if (error)
     return error;

   if (!passwd.empty())
   {

      char *hashedPassword;
      std::string saltStr;

      // Ideally use crypto_gensalt to replace the salt, base64, and manual generation
      // of the $6$ ... $ part of the passwd entry. That will track improvements over
      // SHA512 and pick the best hash for each system. This should be fine for now especially
      // as we evaluate if this configuration is helpful.
      std::vector<unsigned char> saltVec;
      Error error = core::system::crypto::random(16, saltVec);
      if (error)
         return error;

      error = core::system::crypto::base64Encode(saltVec, saltStr);
      if (error)
         return error;

      // Hash the new password using $6 = SHA512. NOTE: the returned value points to static memory so this is not threadsafe!
      hashedPassword = crypt(const_cast<char*>(passwd.c_str()), std::string("$6$" + saltStr + "$").c_str());
      if (hashedPassword == NULL)
         return systemError(boost::system::errc::io_error, "Encryption failed for updating /etc/shadow", ERROR_LOCATION);

      FILE* pShadowFile = fopen("/etc/shadow", "a");
      if (pShadowFile == nullptr)
         return systemError(boost::system::errc::no_such_file_or_directory, "Failed to open /etc/shadow for createUser", ERROR_LOCATION);

      struct spwd shadowEntry;
      shadowEntry.sp_namp = const_cast<char*>(username.c_str());
      shadowEntry.sp_pwdp = strdup(hashedPassword);
      shadowEntry.sp_lstchg = -1;
      shadowEntry.sp_min = -1;
      shadowEntry.sp_max = -1;
      shadowEntry.sp_warn = -1;
      shadowEntry.sp_inact = -1;
      shadowEntry.sp_expire = -1;
      shadowEntry.sp_flag = 0;

      // Write the new entry to the shadow file
      if (putspent(&shadowEntry, pShadowFile) != 0)
      {
         int localErrno = errno;
         error = systemError(
            boost::system::errc::io_error,
            "Failed to write to /etc/shadow with error: (" +
               std::to_string(localErrno) +
               ") " +
               strerror(localErrno),
            ERROR_LOCATION);
      }

      free(shadowEntry.sp_pwdp);

      fclose(pShadowFile);
   }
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

Error addUserToGroup(const std::string& username,
                     const uint32_t gid)
{
   Error error = Success();

   // Check that the user exists first
   struct passwd* pwd = getpwnam(username.c_str());
   if (pwd == nullptr)
      return systemError(boost::system::errc::no_such_file_or_directory, "Unable to add user to group because user does not exist: " + username, ERROR_LOCATION);

   struct group* grp = getgrgid(gid);
   if (grp == nullptr)
      return systemError(boost::system::errc::no_such_file_or_directory, "Unable to add user to group because group does not exist: " + std::to_string(gid), ERROR_LOCATION);

   std::vector<char*> newMembers;
   for (char** member = grp->gr_mem; *member != nullptr; member++)
   {
      if (strcmp(*member, username.c_str()) == 0)
         return Success();

      
      newMembers.push_back(*member);
   }

   newMembers.push_back(const_cast<char*>(username.c_str()));
   newMembers.push_back(nullptr);

   grp->gr_mem = &newMembers[0];

   // Now delete the old group entry
   std::string groupMatch = grp->gr_name;
   groupMatch += ":" + std::string(grp->gr_passwd) + ":" + std::to_string(grp->gr_gid) + ":[^\\n]*\\n";
   std::string groupFile = file_utils::readFile(FilePath("/etc/group"));
   std::vector<std::string> groupSplit;
   boost::algorithm::split_regex(groupSplit, groupFile, boost::regex(groupMatch));
   if (groupSplit.size() != 2)
      return systemError(boost::system::errc::io_error, "Failed to find group entry in /etc/group", ERROR_LOCATION);

   groupFile = groupSplit[0] + groupSplit[1];
   file_utils::writeFile(FilePath("/etc/group"), groupFile);

   // Now add the new entry
   FILE* pGroupFile = fopen("/etc/group", "a");
   if (pGroupFile == nullptr)
      return systemError(boost::system::errc::no_such_file_or_directory, "Failed to open /etc/group", ERROR_LOCATION);

   if (putgrent(grp, pGroupFile) != 0)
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

#endif //!__APPLE__

} // namespace user
} // namespace system
} // namespace server_core
} // namespace rstudio
