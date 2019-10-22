/*
 * ServerAuthHandlerOverlay.cpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

void syncNamedUsersState()
{
   // create and send message to indicate that other nodes need to perform
   // a full resync of named user state
   json::Object data;
   DistributedEvent event(DistEvtSyncNamedUsers, data, "server");

   Error error = core::distributed_events::emitDistributedEvent(kDistEvtTargetServer,
                                                                kDistEvtTargetServer,
                                                                event);
   if (error)
      LOG_ERROR(error);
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

   return Error(boost::system::errc::resource_unavailable_try_again,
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

   writeStringToFile(namedUsersFile(), contents);

   s_userListSeq = seq + 1;
   s_userListUid = uid;
   s_namedUsers = users;

   return true;
}

Error initializeNamedUsers()
{
   boost::unique_lock<boost::timed_mutex> lock(s_mutex);

   // ensure the user file exists
   FilePath usersFile = namedUsersFile();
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

      std::string uid;
      std::copy(randomBytes.begin(), randomBytes.end(), std::back_inserter(uid));

      writeUserLicenseFile(lock, s_userListSeq, uid, json::Array());
   }

   // ensure only the server user can access it
   if (core::system::effectiveUserIsRoot())
   {
      Error error = file_utils::changeOwnership(usersFile, options().serverUser());
      if (error)
      {
         LOG_ERROR_MESSAGE("Could not change ownership of user license file at " +
                           usersFile.getAbsolutePath());
         return error;
      }
   }

   Error error = core::system::changeFileMode(usersFile, core::system::UserReadWriteMode);
   if (error)
   {
      LOG_ERROR_MESSAGE("Could not set user license file permissions at " +
                        usersFile.getAbsolutePath());
      return error;
   }

   return reloadNamedUsers(lock);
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

   *pObject = val.getObject();
   return true;
}

Error updateLastSignin(const boost::unique_lock<boost::timed_mutex>& lock,
                       const std::string& username)
{
   BOOST_ASSERT(lock.owns_lock());

   json::Object userObj;
   if (!getUserObject(lock, s_namedUsers, username, &userObj))
      return Success();

   userObj["lastSignin"] = http::util::httpDate();

   if (writeUserLicenseFile(lock, s_userListSeq, s_userListUid, s_namedUsers))
      return Success();
   else
      return Error(boost::system::errc::resource_unavailable_try_again,
                   "Could not update last signin because user list lock could not be acquired",
                   ERROR_LOCATION);
}

namespace overlay {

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
         return Error(boost::system::errc::resource_unavailable_try_again,
                      "Named user licensing system temporarily unavailable",
                      ERROR_LOCATION);
      }

      // check to see if the user is in the list of named users
      json::Object userObj;
      bool userIsNamedUser = getUserObject(lock, s_namedUsers, username, &userObj);

      // if the user is already a named user, then they are licensed
      if (userIsNamedUser)
      {
         *pLicensed = true;

         error = updateLastSignin(lock, username);
         if (error)
         {
            boost::this_thread::sleep(boost::posix_time::seconds(1));
            continue;
         }
      }

      // since the user is not already a named user, we need to either make them one
      // (by assigning them as an overflow user), or we've run out of spaces for the
      // license and auth should fail
      bool dirty = false;
      json::Array namedUsers = s_namedUsers;
      if (namedUsers.getSize() >= activation::users() * 2)
      {
         // we appear to be full - however, overflow users expire after one year,
         // so if any of the overflow users are expired, remove them from the list
         boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
         for (auto iter = namedUsers.begin(); iter != namedUsers.end();)
         {
            json::Value val = *iter;

            if (val.getType() == json::Type::OBJECT)
            {
               json::Object userObj = val.getObject();

               std::string lastSigninStr;
               bool isOverflowUser = false;
               Error error = json::readObject(userObj,
                                              "lastSignin", &lastSigninStr,
                                              "isOverflow", &isOverflowUser);
               if (error)
               {
                  LOG_ERROR_MESSAGE("Invalid user object found in user license file: " +
                                    namedUsersFile().getAbsolutePath());
                  LOG_ERROR(error);
                  ++iter;
                  continue;
               }

               if (!isOverflowUser)
               {
                  ++iter;
                  continue;
               }

               boost::posix_time::ptime time = http::util::parseHttpDate(lastSigninStr);
               if ((now - time) >= boost::posix_time::time_duration(kHoursInOneYear, 0, 0))
               {
                  iter = namedUsers.erase(iter);
                  dirty = true;
                  continue;
               }
            }

            ++iter;
         }

         if (namedUsers.getSize() >= activation::users() * 2)
         {
            *pLicensed = false;
            if (dirty)
            {
               if (writeUserLicenseFile(lock, s_userListSeq, s_userListUid, namedUsers))
                  syncNamedUsersState();
            }
            return Success();
         }
      }

      userObj["userName"] = username;
      userObj["isOverflow"] = true;
      userObj["lastSignin"] = http::util::httpDate();

      namedUsers.push_back(userObj);

      if (writeUserLicenseFile(lock, s_userListSeq, s_userListUid, namedUsers))
      {
         syncNamedUsersState();

         *pLicensed = true;
         return Success();
      }
      else
      {
         error = Error(boost::system::errc::resource_unavailable_try_again,
                       "Could not add overflow user because exlusive lock to named users file "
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
                                               boost::get_system_time() + boost::posix_time::seconds(5));
   if (!lock.owns_lock())
   {
      LOG_ERROR(Error(boost::system::errc::resource_unavailable_try_again,
                      "Could not determine if license bar should be shown - named user "
                         "licensing system temporarily unavailable",
                      ERROR_LOCATION));
      return false;
   }

   // check to see if we have any overflow users that have signed in within the last day
   boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
   for (const json::Value& val : s_namedUsers)
   {
      if (val.getType() == json::Type::OBJECT)
      {
         json::Object userObj = val.getObject();

         std::string lastSigninStr;
         bool isOverflowUser = false;
         Error error = json::readObject(userObj,
                                        "lastSignin", &lastSigninStr,
                                        "isOverflow", &isOverflowUser);
         if (error)
         {
            LOG_ERROR_MESSAGE("Invalid user object found in user license file: " +
                              namedUsersFile().getAbsolutePath());
            LOG_ERROR(error);
            continue;
         }

         if (!isOverflowUser)
            continue;

         boost::posix_time::ptime time = http::util::parseHttpDate(lastSigninStr);
         if ((now - time) <= boost::posix_time::time_duration(24, 0, 0))
            return true;
      }
   }

   return false;
}

bool isUserListCookieValid(const std::string& cookieValue)
{
   return cookieValue == s_userListUid;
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
      boost::unique_lock<boost::timed_mutex> lock(s_mutex);
      reloadNamedUsers(lock, true);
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



