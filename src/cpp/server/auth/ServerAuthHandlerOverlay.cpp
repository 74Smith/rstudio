/*
 * ServerAuthHandlerOverlay.cpp
 *
 * Copyright (C) 2019 by RStudio, PBC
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


#include <server/auth/ServerAuthHandler.hpp>

#include "../load_balancer/LoadBalancer.hpp"
#include "../ServerDistributedEvents.hpp"

#include <core/activation/Activation.hpp>
#include <core/DistributedEvents.hpp>
#include <core/FileLock.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/http/Util.hpp>
#include <core/system/Crypto.hpp>
#include <core/system/FileMode.hpp>
#include <core/Thread.hpp>

#include <server_core/http/SecureCookie.hpp>

#include <shared_core/json/Json.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace auth {
namespace handler {

boost::timed_mutex s_mutex;
std::atomic_bool s_syncing(false);
json::Array s_namedUsers;
std::string s_userListUid;
uint64_t s_userListSeq = 0;

static constexpr unsigned int kHoursInOneYear = 365 * 24;

void onCookieRevoked(const std::string& cookie)
{
   // encrypt cookie using secure cookie key
   std::string iv;
   std::string encryptedCookie;
   core::system::crypto::encryptDataAsBase64EncodedString(cookie,
                                                          core::http::secure_cookie::getKey(),
                                                          &iv,
                                                          &encryptedCookie);

   // create and send revoked cookie distributed event
   json::Object data;
   data["iv"] = iv;
   data["payload"] = encryptedCookie;
   DistributedEvent event(DistEvtRevokedCookie, data, "server");

   Error error = core::distributed_events::emitDistributedEvent(kDistEvtTargetServer,
                                                                kDistEvtTargetServer,
                                                                event);
   if (error)
      LOG_ERROR(error);
}

void syncNamedUsersState(const boost::unique_lock<boost::timed_mutex>& lock)
{
   // create and send message to resync state with other nodes
   // we send the full state of the user list over the network
   // instead of relying on the other nodes to read it from disk
   // to avoid overhead associated with file locking and NFS
   json::Object data;
   data["seq"] = s_userListSeq;
   data["uid"] = s_userListUid;
   data["users"] = s_namedUsers;
   DistributedEvent event(DistEvtSyncNamedUsers, data, "server");

   Error error = core::distributed_events::emitDistributedEvent(kDistEvtTargetServer,
                                                                kDistEvtTargetServer,
                                                                event);
   if (error)
      LOG_ERROR(error);
}

void lockAndSyncNamedUsersState()
{
   boost::unique_lock<boost::timed_mutex> lock(s_mutex,
                                               boost::get_system_time() + boost::posix_time::seconds(5));
   if (!lock.owns_lock())
   {
      LOG_ERROR_MESSAGE("Could not sync named user state - "
                        "licensing system temporarily unavailable");
      return;
   }

   syncNamedUsersState(lock);
}

FilePath namedUsersFile()
{
   return getServerPathOption(kSharedStoragePath).completeChildPath("users");
}

FilePath namedUsersLockFile()
{
   return getServerPathOption(kSharedStoragePath).completeChildPath("users.lock");
}

Error reloadNamedUsers(const boost::unique_lock<boost::timed_mutex>& lock,
                       bool blockForever = false)
{
   BOOST_ASSERT(lock.owns_lock());

   // gain exclusive access to the file
   for (int numAttempts = 0; (numAttempts < 10 || blockForever); ++numAttempts)
   {
      boost::shared_ptr<FileLock> lock = FileLock::createDefault();
      ScopedFileLock fileLock(lock, namedUsersLockFile());
      Error error = fileLock.error();
      if (error)
      {
         // some other process owns the lock on this file - keep trying
         boost::this_thread::sleep(boost::posix_time::seconds(1));
         continue;
      }

      // read the current contents into memory
      std::string fileContents;
      error = readStringFromFile(namedUsersFile(), &fileContents);
      if (error)
         return error;

      if (!fileContents.empty())
      {
         // parse the contents as json
         json::Value val;
         error = val.parse(fileContents);
         if (error)
         {
            LOG_ERROR_MESSAGE("User license file is invalid: " + namedUsersFile().getAbsolutePath());
            return error;
         }

         if (val.getType() != json::Type::OBJECT)
         {
            LOG_ERROR_MESSAGE("User license file is invalid");
            return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);
         }

         error = json::readObject(val.getObject(),
                                  "uid", &s_userListUid,
                                  "seq", &s_userListSeq,
                                  "users", &s_namedUsers);
         if (error)
         {
            LOG_ERROR_MESSAGE("User license file is invalid: " + namedUsersFile().getAbsolutePath());
            return error;
         }
      }
      else
      {
         s_userListSeq = 0;
         s_userListUid.clear();
         s_namedUsers.clear();
      }

      return Success();
   }

   return systemError(boost::system::errc::resource_unavailable_try_again,
                      "Could not get exlucisve lock to named users file: " +
                         namedUsersLockFile().getAbsolutePath(),
                      ERROR_LOCATION);
}

bool writeUserLicenseFile(const boost::unique_lock<boost::timed_mutex>& lock,
                          uint64_t seq,
                          const std::string& uid,
                          const json::Array& users)
{
   BOOST_ASSERT(lock.owns_lock());

   // gain exclusive access to the file
   ScopedFileLock fileLock(FileLock::createDefault(), namedUsersLockFile());
   Error error = fileLock.error();
   if (error)
   {
      // some other process owns the lock on this file -
      // attempting to reconcile writes between multiple processes
      // would be too complicated, so we just consider this operation a failure
      return false;
   }

   // check to make sure the sequences match - if not, the write should fail
   // as our state is not synced with reality (what is on disk)
   std::string fileContents;
   error = readStringFromFile(namedUsersFile(), &fileContents);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   if (!fileContents.empty())
   {
      // parse the contents as json
      json::Value val;
      error = val.parse(fileContents);
      if (error)
      {
         LOG_ERROR_MESSAGE("User license file is invalid: " + namedUsersFile().getAbsolutePath());
         return false;
      }

      if (val.getType() != json::Type::OBJECT)
      {
         LOG_ERROR_MESSAGE("User license file is invalid");
         return false;
      }

      uint64_t sequence;
      error = json::readObject(val.getObject(),
                               "seq", &sequence);
      if (error)
      {
         LOG_ERROR_MESSAGE("User license file is invalid: " + namedUsersFile().getAbsolutePath());
         return false;
      }

      if (seq != sequence)
      {
         // we have an out-of-date view of the licensed users
         // refresh that view before returning so subsequent attempts
         // will succeed
         error = json::readObject(val.getObject(),
                                  "uid", &s_userListUid,
                                  "seq", &s_userListSeq,
                                  "users", &s_namedUsers);
         if (error)
            LOG_ERROR_MESSAGE("User license file is invalid: " + namedUsersFile().getAbsolutePath());

         return false;
      }
   }

   json::Object obj;
   obj["seq"] = seq + 1;
   obj["uid"] = uid;
   obj["users"] = users;
   std::string contents = obj.write();

   error = writeStringToFile(namedUsersFile(), contents);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   s_userListSeq = seq + 1;
   s_userListUid = uid;
   s_namedUsers = users;

   return true;
}

bool jsonObjectIsUser(const boost::unique_lock<boost::timed_mutex>& lock,
                      const std::string& username,
                      const json::Value& val)
{
   BOOST_ASSERT(lock.owns_lock());

   if (val.getType() != json::Type::OBJECT)
      return false;

   std::string user;
   Error error = json::readObject(val.getObject(), "username", &user);
   if (error)
      LOG_ERROR(error);

   return user == username;
}

bool getUserObject(const boost::unique_lock<boost::timed_mutex>& lock,
                   const json::Array& namedUsers,
                   const std::string& username,
                   json::Object* pObject)
{
   BOOST_ASSERT(lock.owns_lock());

   auto findUser = boost::bind(jsonObjectIsUser, boost::cref(lock), username, _1);
   auto iter = std::find_if(namedUsers.begin(), namedUsers.end(), findUser);
   if (iter == namedUsers.end())
      return false;

   json::Value val = *iter;
   if (val.getType() != json::Type::OBJECT)
      return false;

   *pObject = val.getValue<json::Object>();
   return true;
}

template<typename T>
Error updateUserProperty(const boost::unique_lock<boost::timed_mutex>& lock,
                         const std::string& username,
                         const std::string& property,
                         const T& value,
                         bool generateNewUid = false)
{
   BOOST_ASSERT(lock.owns_lock());

   json::Array namedUsers = s_namedUsers;

   auto findUser = boost::bind(jsonObjectIsUser, boost::cref(lock), username, _1);
   auto iter = std::find_if(namedUsers.begin(), namedUsers.end(), findUser);
   if (iter == namedUsers.end())
      return Success();

   json::Value val = *iter;
   if (val.getType() != json::Type::OBJECT)
      return Success();

   json::Object userObj = val.getObject();
   userObj[property] = value;

   std::string uid = s_userListUid;
   if (generateNewUid)
      uid = core::system::generateUuid(false);

   if (writeUserLicenseFile(lock, s_userListSeq, uid, namedUsers))
      return Success();
   else
      return systemError(boost::system::errc::resource_unavailable_try_again,
                         "Could not update user property " + property +
                            " because user list lock could not be acquired",
                         ERROR_LOCATION);
}

Error updateLastSignin(const boost::unique_lock<boost::timed_mutex>& lock,
                       const std::string& username)
{
   return updateUserProperty(lock, username, "lastSignin", http::util::httpDate());
}

bool isUserLocked(const json::Object& userObj)
{
   bool locked = false;
   Error error = json::readObject(userObj, "locked", &locked);
   if (error)
   {
      LOG_ERROR_MESSAGE("Invalid user object " + userObj.write() + " found in users file: " +
                        namedUsersFile().getAbsolutePath());
      LOG_ERROR(error);
      return false;
   }

   return locked;
}

bool isUserActive(const json::Object& userObj)
{
   if (isUserLocked(userObj))
      return false;

   std::string lastSigninStr;
   Error error = json::readObject(userObj, "lastSignin", &lastSigninStr);
   if (error)
   {
      LOG_ERROR_MESSAGE("Invalid user object " + userObj.write() + " found in users file: " +
                        namedUsersFile().getAbsolutePath());
      LOG_ERROR(error);
      return false;
   }

   boost::posix_time::ptime lastSignin = http::util::parseHttpDate(lastSigninStr);
   return boost::posix_time::microsec_clock::universal_time() - lastSignin <
         boost::posix_time::time_duration(kHoursInOneYear, 0, 0);
}

json::Array getActiveUsers(const json::Array& users)
{
   json::Array activeUsers;
   for (const json::Value& val : users)
   {
      if (val.getType() != json::Type::OBJECT)
         continue;

      json::Object userObj = val.getObject();
      if (isUserActive(userObj))
         activeUsers.push_back(userObj.clone());
   }

   return activeUsers;
}

Error initializeNamedUsers()
{
   FilePath usersFile = namedUsersFile();

   // first, if we are running as root, attempt to fixup the user file permissions
   // we attempt to do this to be more flexible in allowing
   // admins to change the server-user when convenient
   if (core::system::effectiveUserIsRoot())
   {
      if (usersFile.exists())
      {
         Error error = file_utils::changeOwnership(usersFile, options().serverUser());
         if (error)
         {
            error.addProperty("description",
                              "Could not change owner for path " + usersFile.getAbsolutePath() +
                                 ". Is root squash enabled?");
            LOG_ERROR(error);
         }
      }

      // now that we have attempted to fix up permissions on the file, lower privilege
      // we want to ensure the file is created by the server user itself instead of root,
      // as root is problematic (i.e. has no actual permissions) on root squash mounts
      Error error = core::system::temporarilyDropPriv(options().serverUser());
      if (error)
         return error;
   }

   boost::unique_lock<boost::timed_mutex> lock(s_mutex);

   // ensure the user file exists
   if (!usersFile.exists())
   {
      Error error = usersFile.ensureFile();
      if (error)
      {
         LOG_ERROR_MESSAGE("Could not create user license file at " +
                           usersFile.getAbsolutePath());
         return error;
      }

      // write initial file contents
      std::vector<unsigned char> randomBytes;
      error = core::system::crypto::random(16, &randomBytes);
      if (error)
         return error;

      std::string uid = core::system::generateUuid(false);

      // attempt to write the user license file - if this fails,
      // some other process created it, which is okay - the next
      // write attempt to the file will fail, and we will reload
      // the file with its latest state and retry the operation
      writeUserLicenseFile(lock, s_userListSeq, uid, json::Array());
   }

   // ensure only the server user can access it
   if (core::system::effectiveUserIsRoot())
   {
      Error error = file_utils::changeOwnership(usersFile, options().serverUser());
      if (error)
      {
         error.addProperty("description",
                           "Could not change owner for path " + usersFile.getAbsolutePath() +
                              ". Is root squash enabled?");
         LOG_ERROR(error);
      }
   }

   Error error = core::system::changeFileMode(usersFile, core::system::UserReadWriteMode);
   if (error)
   {
      error.addProperty("description",
                        "Could not set user license file permissions to 600 on " + usersFile.getAbsolutePath() +
                           ". Is root squash enabled?");
      LOG_ERROR(error);
   }

   error = reloadNamedUsers(lock);
   if (error)
      return error;

   // ensure that there are not too many active users defined in the list
   // if so, we need to forcefully lock some of the users
   uint32_t users = activation::users();
   if (users > 0)
   {
      json::Array activeUsers = getActiveUsers(s_namedUsers);
      if (activeUsers.getSize() > users * 2)
      {
         LOG_ERROR_MESSAGE("Found " + safe_convert::numberToString(activeUsers.getSize()) + " users "
                           "in named users file, but license only supports a maximum of " +
                           safe_convert::numberToString(users) + " - forcefully locking some "
                           "users to get to the limit");

         uint32_t numUsersToLock = activeUsers.getSize() - (users * 2);
         uint32_t numUsersLocked = 0;

         json::Array namedUsers = s_namedUsers;
         for (const json::Value& val : namedUsers)
         {
            if (val.isObject())
            {
               json::Object userObj = val.getObject();
               if (!isUserLocked(userObj))
               {
                  userObj["locked"] = true;
                  if (++numUsersLocked == numUsersToLock)
                     break;
               }
            }
         }


         // write updated user license file - note we do not attempt a sync here
         // because we are still initializing and cannot send distributed events yet
         writeUserLicenseFile(lock, s_userListSeq, s_userListUid, namedUsers);
      }
   }

   // now that we have fully initialized, restore root privilege
   // so the rest of initialization routines have proper permissions
   if (core::system::realUserIsRoot())
   {
      error = core::system::restorePriv();
      if (error)
         return error;
   }

   return Success();
}

namespace overlay {

unsigned int getActiveUserCount()
{
   if (activation::users() == 0)
      return 0;

   boost::unique_lock<boost::timed_mutex> lock(s_mutex,
                                               boost::get_system_time() + boost::posix_time::seconds(5));
   if (!lock.owns_lock())
   {
      LOG_ERROR_MESSAGE("Could not determine active user count - named user "
                        "licensing system temporarily unavailable");
      return 0;
   }

   return getActiveUsers(s_namedUsers).getSize();
}

json::Array getLicensedUsers()
{
   if (activation::users() == 0)
      return json::Array();

   boost::unique_lock<boost::timed_mutex> lock(s_mutex,
                                               boost::get_system_time() + boost::posix_time::seconds(5));
   if (!lock.owns_lock())
   {
      LOG_ERROR_MESSAGE("Could not determine active users - named user licensing "
                        "system temporarily unavailable");
      return json::Array();
   }

   json::Array licensedUsers;
   for (const json::Value& val : s_namedUsers)
   {
      if (val.isObject())
      {
         json::Object userObj = val.getObject();

         std::string username;
         Error error = json::readObject(userObj, "username", &username);
         if (error)
         {
            LOG_ERROR(error);
            continue;
         }

         std::string status;
         bool isLocked = isUserLocked(userObj);
         if (isLocked)
         {
            status = "Locked";
         }
         else
         {
            bool isActive = isUserActive(userObj);
            status = isActive ? "Active" : "Inactive";
         }

         json::Object licensedUser;
         licensedUser["username"] = username;
         licensedUser["status"] = status;

         licensedUsers.push_back(licensedUser);
      }
   }

   return licensedUsers;
}

Error lockUser(boost::asio::io_service& ioService,
               const std::string& username)
{
   if (activation::users() == 0)
      return Success();

   boost::unique_lock<boost::timed_mutex> lock(s_mutex,
                                               boost::get_system_time() + boost::posix_time::seconds(5));

   if (!lock.owns_lock())
   {
      return systemError(boost::system::errc::resource_unavailable_try_again,
                         "Named user licensing system temporarily unavailable",
                         ERROR_LOCATION);
   }

   // ensure a new uid is generated when locking the user - this will cause
   // existing users that are signed in to be required to sign back in to
   // ensure that they are not locked out
   Error error = updateUserProperty(lock, username, "locked", true, true);
   if (!error)
   {
      // post to the io service to sync user state on next loop
      // this has to be posted or for some reason, this distributed event
      // connection will block the thread (some weird interaction between
      // the handler this is running on and the blocking http sender)
      ioService.post(lockAndSyncNamedUsersState);
   }

   return error;
}

Error unlockUser(boost::asio::io_service& ioService,
                 const std::string& username)
{
   if (activation::users() == 0)
      return Success();

   boost::unique_lock<boost::timed_mutex> lock(s_mutex,
                                               boost::get_system_time() + boost::posix_time::seconds(5));

   if (!lock.owns_lock())
   {
      return systemError(boost::system::errc::resource_unavailable_try_again,
                         "Named user licensing system temporarily unavailable",
                         ERROR_LOCATION);
   }

   // we can only unlock a user if it wouldn't put us over the active user limit
   if (getActiveUsers(s_namedUsers).getSize() >= activation::users() * 2)
   {
      return systemError(boost::system::errc::operation_not_permitted,
                         "The maximum amount of users for the license has been reached. "
                            "Either lock more users to get under the limit and try again, "
                            "or purchase a license with a greater limit.",
                         ERROR_LOCATION);
   }

   Error error = updateUserProperty(lock, username, "locked", false, false);
   if (!error)
   {
      // post to the io service to sync user state on next loop
      // this has to be posted or for some reason, this distributed event
      // connection will block the thread (some weird interaction between
      // the handler this is running on and the blocking http sender)
      ioService.post(lockAndSyncNamedUsersState);
   }

   return error;
}

Error isUserLicensed(const std::string& username,
                     bool* pLicensed)
{
   Error error = Success();
   for (int numTries = 0; numTries < 3; ++numTries)
   {
      // if named user licensing is not enabled, consider them to be licensed
      if (activation::users() == 0)
      {
         *pLicensed = true;
         return Success();
      }

      boost::unique_lock<boost::timed_mutex> lock(s_mutex,
                                                  boost::get_system_time() + boost::posix_time::seconds(5));
      if (!lock.owns_lock())
      {
         return systemError(boost::system::errc::resource_unavailable_try_again,
                            "Named user licensing system temporarily unavailable",
                             ERROR_LOCATION);
      }

      // check to see if the user is in the list of named users
      json::Object userObj;
      bool userIsNamedUser = getUserObject(lock, s_namedUsers, username, &userObj);

      // if the user is already a named user, then they are licensed as long as they
      // have been active within the year - otherwise, we need to attempt to reactivate
      // them, which is only possible if we are under the active user limit
      if (userIsNamedUser)
      {
         // if the user is a locked user, they should not be allowed to sign in
         if (isUserLocked(userObj))
         {
            *pLicensed = false;
            return Success();
         }

         bool isActive = isUserActive(userObj);

         if (isActive)
         {
            *pLicensed = true;

            error = updateLastSignin(lock, username);
            if (error)
            {
               boost::this_thread::sleep(boost::posix_time::seconds(1));
               continue;
            }

            syncNamedUsersState(lock);
            return Success();
         }
         else
         {
            // user is inactive, so we need to make sure they can become active
            // (i.e. current total of active users is less than the limit)
            if (getActiveUsers(s_namedUsers).getSize() < activation::users() * 2)
            {
               // there's more room, so log this user in
               *pLicensed = true;

               error = updateLastSignin(lock, username);
               if (error)
               {
                  boost::this_thread::sleep(boost::posix_time::seconds(1));
                  continue;
               }

               syncNamedUsersState(lock);
               return Success();
            }
            else
            {
               // license slots are all full
               *pLicensed = false;
               return Success();
            }
         }
      }

      // since the user is not already a named user, we need to either make them one
      // (by assigning them as an active user), or we've run out of spaces for the
      // license and auth should fail
      json::Array namedUsers = s_namedUsers;
      if (getActiveUsers(namedUsers).getSize() >= activation::users() * 2)
      {
         *pLicensed = false;
         return Success();
      }

      // there's more room within the license to add another active user, so add them!
      userObj["username"] = username;
      userObj["locked"] = false;
      userObj["lastSignin"] = http::util::httpDate();

      namedUsers.push_back(userObj);

      if (writeUserLicenseFile(lock, s_userListSeq, s_userListUid, namedUsers))
      {
         syncNamedUsersState(lock);

         *pLicensed = true;
         return Success();
      }
      else
      {
         error = systemError(boost::system::errc::resource_unavailable_try_again,
                             "Could not add named user because exlusive lock to named users file "
                                "could not be acquired: " + namedUsersLockFile().getAbsolutePath(),
                             ERROR_LOCATION);
         boost::this_thread::sleep(boost::posix_time::seconds(1));
      }
   }

   return error;
}

bool shouldShowUserLicenseWarning()
{
   // if name user licensing is not enabled, we should not show the license warning bar
   if (activation::users() == 0)
      return false;

   boost::unique_lock<boost::timed_mutex> lock(s_mutex,
                                               boost::get_system_time() + boost::posix_time::milliseconds(250));
   if (!lock.owns_lock())
   {
      LOG_DEBUG_MESSAGE("Could not determine if license bar should be shown - named user "
                         "licensing system temporarily unavailable");
      return false;
   }

   // check to see if the number of active users is greater than the allowed amount
   return getActiveUsers(s_namedUsers).getSize() > activation::users();
}

bool isUserListCookieValid(const std::string& cookieValue)
{
   if (activation::users() == 0)
      return true;

   boost::unique_lock<boost::timed_mutex> lock(s_mutex,
                                               boost::get_system_time() + boost::posix_time::milliseconds(250));
   if (!lock.owns_lock())
   {
      LOG_DEBUG_MESSAGE("Could not determine if user cookie is valid - named user "
                         "licensing system temporarily unavailable");
      return true;
   }

   return boost::starts_with(cookieValue, s_userListUid);
}

std::string getUserListCookieValue()
{
   return s_userListUid;
}

void handleDistributedEvent(const DistributedEvent& event)
{
   const json::Object& data = event.data();

   if (event.type() == DistEvtRevokedCookie)
   {
      // decrypt cookie and store it in the cache
      std::string iv, payload;
      Error error = json::readObject(data,
                                     "iv", &iv,
                                     "payload", &payload);

      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      std::string cookie;
      error = core::system::crypto::decryptBase64EncodedString(
               payload, core::http::secure_cookie::getKey(), iv, &cookie);

      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      insertRevokedCookie(RevokedCookie(cookie));
   }
   else if (event.type() == DistEvtSyncNamedUsers)
   {
      json::Object data = event.data();

      uint64_t seq = 0;
      std::string uid;
      json::Array users;
      Error error = json::readObject(data,
                                     "seq", &seq,
                                     "uid", &uid,
                                     "users", &users);
      if (error)
      {
         LOG_ERROR_MESSAGE("Could not synchronize named user state");
         LOG_ERROR(error);
      }
      else
      {
         boost::unique_lock<boost::timed_mutex> lock(s_mutex);

         // only update the data if it's not stale
         if (seq > s_userListSeq)
         {
            s_userListSeq = seq;
            s_userListUid = uid;
            s_namedUsers = users;
         }
      }
   }
}

core::Error initialize()
{
   // handle revoked cookie distributed events coming from other rserver processes
   if (load_balancer::isLoadBalanced())
   {
      distributed_events::addServerDistributedEventHandler(handleDistributedEvent);
   }

   return initializeNamedUsers();
}

} // namespace overlay

} // namespace handler
} // namespace auth
} // namespace server
} // namespace rstudio



