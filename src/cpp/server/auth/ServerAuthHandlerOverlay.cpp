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

boost::mutex s_mutex;
json::Array s_namedUsers;
std::string s_userListUid;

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

FilePath namedUsersFile()
{
   return getServerPathOption(kSharedStoragePath).completeChildPath("users");
}

Error reloadNamedUsers(const boost::unique_lock<boost::mutex>& lock)
{
   BOOST_ASSERT(lock.owns_lock());

   // read the current contents into memory
   std::string fileContents;
   Error error = readStringFromFile(namedUsersFile(), &fileContents);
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
                               "users", &s_namedUsers);
      if (error)
      {
         LOG_ERROR_MESSAGE("User license file is invalid: " + namedUsersFile().getAbsolutePath());
         return error;
      }
   }
   else
   {
      s_userListUid.clear();
      s_namedUsers.clear();
   }

   return Success();
}

void writeUserLicenseFile(const boost::unique_lock<boost::mutex>& lock)
{
   BOOST_ASSERT(lock.owns_lock());

   json::Object obj;
   obj["uid"] = s_userListUid;
   obj["users"] = s_namedUsers;
   std::string contents = obj.write();
   writeStringToFile(namedUsersFile(), contents);
}

Error initializeNamedUsers()
{
   boost::unique_lock<boost::mutex> lock(s_mutex);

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

      std::copy(randomBytes.begin(), randomBytes.end(), std::back_inserter(s_userListUid));
      writeUserLicenseFile(lock);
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

   reloadNamedUsers(lock);

   return Success();
}

bool jsonObjectIsUser(const boost::unique_lock<boost::mutex>& lock,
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

bool getUserObject(const boost::unique_lock<boost::mutex>& lock,
                   const std::string& username,
                   json::Object* pObject)
{
   BOOST_ASSERT(lock.owns_lock());

   auto findUser = boost::bind(jsonObjectIsUser, boost::cref(lock), username, _1);
   auto iter = std::find_if(s_namedUsers.begin(), s_namedUsers.end(), findUser);
   if (iter == s_namedUsers.end())
      return false;

   json::Value val = *iter;
   if (val.getType() != json::Type::OBJECT)
      return false;

   *pObject = val.getObject();
   return true;
}

void updateLastSignin(const boost::unique_lock<boost::mutex>& lock,
                      const std::string& username)
{
   BOOST_ASSERT(lock.owns_lock());

   json::Object userObj;
   if (!getUserObject(lock, username, &userObj))
      return;

   userObj["lastSignin"] = http::util::httpDate();
   writeUserLicenseFile(lock);
}

namespace overlay {

bool isUserLicensed(const std::string& username)
{
   // if named user licensing is not enabled, consider them to be licensed
   if (activation::users() == 0)
      return true;

   boost::unique_lock<boost::mutex> lock(s_mutex);

   // check to see if the user is in the list of named users
   json::Object userObj;
   bool userIsNamedUser = getUserObject(lock, username, &userObj);

   // if the user is already a named user, then they are licensed
   if (userIsNamedUser)
   {
      updateLastSignin(lock, username);
      return true;
   }

   // since the user is not already a named user, we need to either make them one
   // (by assigning them as an overflow user), or we've run out of spaces for the
   // license and auth should fail
   if (s_namedUsers.getSize() >= activation::users() * 2)
   {
      // we appear to be full - however, overflow users expire after one year,
      // so if any of the overflow users are expired, remove them from the list
      boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
      for (auto iter = s_namedUsers.begin(); iter != s_namedUsers.end();)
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
               iter = s_namedUsers.erase(iter);
               continue;
            }
         }

         ++iter;
      }

      if (s_namedUsers.getSize() >= activation::users() * 2)
         return false;
   }

   userObj["userName"] = username;
   userObj["isOverflow"] = true;
   userObj["lastSignin"] = http::util::httpDate();

   s_namedUsers.push_back(userObj);
   writeUserLicenseFile(lock);

   return true;
}

bool shouldShowUserLicenseWarning()
{
   // if name user licensing is not enabled, we should not show the license warning bar
   if (activation::users() == 0)
      return false;

   boost::unique_lock<boost::mutex> lock(s_mutex);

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



