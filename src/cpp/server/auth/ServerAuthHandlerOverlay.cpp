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
#include <core/DateTime.hpp>
#include <core/DistributedEvents.hpp>
#include <core/FileLock.hpp>
#include <core/FileSerializer.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/http/Util.hpp>
#include <core/system/Crypto.hpp>
#include <core/Thread.hpp>

#include <server_core/ServerDatabase.hpp>
#include <server_core/http/SecureCookie.hpp>

#include <shared_core/json/Json.hpp>
#include <shared_core/system/User.hpp>

#include <server/ServerOptionsOverlay.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace auth {
namespace handler {

boost::timed_mutex s_mutex;
std::string s_userListUid;
uint64_t s_userListSeq = 0;

static constexpr unsigned int kHoursInOneYear = 365 * 24;

struct User
{
   std::string username;
   bool locked;
   boost::posix_time::ptime lastSignin;
};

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
   json::Object data;
   data["seq"] = s_userListSeq;
   data["uid"] = s_userListUid;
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

Error writeUserLicenseFileToDatabase(const boost::unique_lock<boost::timed_mutex>& lock)
{
   BOOST_ASSERT(lock.owns_lock());

   // gain exclusive access to the file
   for (int numAttempts = 0; numAttempts < 30; ++numAttempts)
   {
      // no file means some other process migrated the data
      if (!namedUsersFile().exists())
         return Success();

      boost::shared_ptr<FileLock> lock = FileLock::createDefault();
      ScopedFileLock fileLock(lock, namedUsersLockFile());
      Error error = fileLock.error();
      if (error)
      {
         // some other process owns the lock on this file - keep trying until
         // the file disappears, indicating that the other process migrated it,
         // or until we can grab the lock so we can do it ourselves
         boost::this_thread::sleep(boost::posix_time::seconds(1));
         continue;
      }

      // read the current contents into memory
      std::string fileContents;
      error = readStringFromFile(namedUsersFile(), &fileContents);
      if (error)
         return error;

      json::Array namedUsers;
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
                                  "uid", s_userListUid,
                                  "seq", s_userListSeq,
                                  "users", namedUsers);
         if (error)
         {
            LOG_WARNING_MESSAGE("User license file is invalid, and will not be imported into the database: " +
                                namedUsersFile().getAbsolutePath());
            return Success();
         }
      }

      std::vector<User> users;
      for (const json::Value& user : namedUsers)
      {
         if (!user.isObject())
         {
            LOG_WARNING_MESSAGE("User license file is invalid, and will not be imported into the database: " +
                                namedUsersFile().getAbsolutePath());
            return Success();
         }

         json::Object userObj = user.getObject();

         std::string lastSignin;
         User namedUser;
         error = json::readObject(userObj,
                                  "username", namedUser.username,
                                  "locked", namedUser.locked,
                                  "lastSignin", lastSignin);
         if (error)
         {
            LOG_WARNING_MESSAGE("User license file is invalid, and will not be imported into the database: " +
                                namedUsersFile().getAbsolutePath());
            return Success();
         }

         namedUser.lastSignin = http::util::parseHttpDate(lastSignin);
         users.push_back(namedUser);
      }

      boost::shared_ptr<IConnection> connection = server_core::database::getConnection();
      Transaction transaction(connection);

      // first, write users to database
      for (const User& user : users)
      {
         std::string lastSignin = date_time::format(user.lastSignin, date_time::kIso8601Format);
         Query query = connection->query("INSERT INTO LicensedUsers VALUES (:un, :locked, :lsi)")
               .withInput(user.username)
               .withInput(user.locked)
               .withInput(lastSignin);

         error = connection->execute(query);
         if (error)
            return error;
      }

      // then, write database metadata
      Query query = connection->query("INSERT INTO LicensedUsersMetaData VALUES (:seq, :uid)")
            .withInput(s_userListSeq)
            .withInput(s_userListUid);

      error = connection->execute(query);
      if (error)
         return error;

      // finally, rename the file to a backup to ensure we don't port it over again in the future
      // but also keep it around so that admins can access it if something went wrong
      FilePath userFile = namedUsersFile();
      FilePath directory = userFile.getParent();
      FilePath newUserFile = directory.completeChildPath("users.bak");
      error = userFile.move(newUserFile);
      if (error)
      {
         // if we cannot backup the file, we will not commit our changes to the database
         // so that we do not unintentionally overwrite the database in the future
         // with an already ported set of data
         error.addProperty("description",
                           "Could not rename named user file " + userFile.getAbsolutePath() +
                              " to " + newUserFile.getAbsolutePath());
         return error;
      }

      transaction.commit();
      return Success();
   }

   return systemError(boost::system::errc::resource_unavailable_try_again,
                      "Could not get exlucisve lock to named users file: " +
                         namedUsersLockFile().getAbsolutePath(),
                      ERROR_LOCATION);
}

Error readLicenseMetaDataFromDatabase(const boost::unique_lock<boost::timed_mutex>& lock)
{
   BOOST_ASSERT(lock.owns_lock());

   boost::shared_ptr<IConnection> connection = server_core::database::getConnection();
   Query query = connection->query("SELECT Sequence, Uid FROM LicensedUsersMetaData")
         .withOutput(s_userListSeq)
         .withOutput(s_userListUid);

   bool dataReturned = false;
   Error error = connection->execute(query, &dataReturned);
   if (error)
      return error;

   if (!dataReturned)
   {
      // no data was returned, indicating that the database hasn't been used yet
      // (and no previous data was imported from the user file)
      // populate initial data
      s_userListSeq = 0;
      s_userListUid = core::system::generateUuid(false);

      Query metadataQuery = connection->query("INSERT INTO LicensedUsersMetaData SELECT (:seq, :uid) "
                                                 "WHERE NOT EXISTS (SELECT * FROM LicensedUsersMetaData)")
            .withInput(s_userListSeq)
            .withInput(s_userListUid);

      error = connection->execute(query);
      if (error)
         return error;
   }

   return Success();
}

Error updateLastSignin(const boost::unique_lock<boost::timed_mutex>& lock,
                       const std::string& username)
{
}

bool isUserActive(const User& user)
{
   return !user.locked &&
         (boost::posix_time::microsec_clock::universal_time() - user.lastSignin <
          boost::posix_time::time_duration(kHoursInOneYear, 0, 0));
}

Error getNumActiveUsers(size_t* pNumActiveUsers,
                        const boost::posix_time::time_duration& maxWait = boost::posix_time::pos_infin)
{
   boost::shared_ptr<IConnection> connection;
   if (maxWait == boost::posix_time::pos_infin)
   {
      if (!server_core::database::getConnection(maxWait, &connection))
      {
         return systemError(boost::system::errc::timed_out,
                            "Timed out attempting to get database connection",
                            ERROR_LOCATION);
      }
   }
   else
   {
      connection = server_core::database::getConnection();
   }

   boost::posix_time::ptime oneYearAgo = boost::posix_time::microsec_clock::universal_time() -
         boost::posix_time::time_duration(kHoursInOneYear, 0, 0);
   std::string expiration = date_time::format(oneYearAgo, date_time::kIso8601Format);

   size_t numActive = 0;
   bool dataReturned = false;
   Query query = connection->query("SELECT count(*) FROM LicensedUsers WERE Locked = false AND LastSignIn > :exp")
         .withInput(expiration)
         .withOutput(numActive);

   Error error = connection->execute(query, &dataReturned);
   if (error)
      return error;

   if (!dataReturned)
   {
      return systemError(boost::system::errc::io_error,
                         "Database returned no count of licensed users",
                         ERROR_LOCATION);
   }

   *pNumActiveUsers = numActive;
   return Success();
}

Error initializeNamedUsers()
{
   boost::unique_lock<boost::timed_mutex> lock(s_mutex);

   // check to see if the named users file exists - if it does
   // we need to migrate its contents to the database
   if (namedUsersFile().exists())
   {
      // attempt to write the user license file - if this fails,
      // some other process created it, which is okay - the next
      // write attempt to the file will fail, and we will reload
      // the file with its latest state and retry the operation
      Error error = writeUserLicenseFileToDatabase(lock);
      if (error)
         return error;
   }

   Error error = readLicenseMetaDataFromDatabase(lock);
   if (error)
      return error;

   // ensure that there are not too many active users defined in the list
   // if so, we need to forcefully lock some of the users
   uint32_t users = activation::users();
   if (users > 0)
   {
      size_t numActiveUsers = 0;
      error = getNumActiveUsers(&numActiveUsers);
      if (error)
         return error;

      if (numActiveUsers > users * 2)
      {
         LOG_ERROR_MESSAGE("Found " + safe_convert::numberToString(numActiveUsers) + " users "
                           "in named users database table, but license only supports a maximum of " +
                           safe_convert::numberToString(users) + " - forcefully locking some "
                           "users to get to the limit");

         uint32_t numUsersToLock = numActiveUsers - (users * 2);
         lockOldestUsers(lock, numUsersToLock);
      }
   }

   return Success();
}

namespace overlay {

unsigned int getActiveUserCount()
{
   if (activation::users() == 0)
      return 0;

   size_t numActiveUsers = 0;
   Error error = getNumActiveUsers(&numActiveUsers, boost::posix_time::seconds(5));
   if (error)
   {
      error.addProperty("description",
                        "Could not determine active user count - named user "
                           "licensing system temporarily unavailable");
      LOG_ERROR(error);
   }

   return numActiveUsers;
}

json::Array getLicensedUsers()
{
   if (activation::users() == 0)
      return json::Array();


   json::Array licensedUsers;
   for (const json::Value& val : s_namedUsers)
   {
      if (val.isObject())
      {
         json::Object userObj = val.getObject();

         std::string username;
         Error error = json::readObject(userObj, "username", username);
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
   // existing users that are signed in to be required to check to
   // ensure that they are not locked out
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
      boost::optional<User> user;
      Error error = getUserDetailsFromDatabase(username, &user);
      if (error)
         return error;

      // if the user is already a named user, then they are licensed as long as they
      // have been active within the year - otherwise, we need to attempt to reactivate
      // them, which is only possible if we are under the active user limit
      if (user.has_value())
      {
         // if the user is a locked user, they should not be allowed to sign in
         if (user.get().locked)
         {
            *pLicensed = false;
            return Success();
         }

         bool userActive = false;
         error = updateLastSignin(lock, username, &userActive);
         if (error)
         {
            boost::this_thread::sleep(boost::posix_time::seconds(1));
            continue;
         }

         if (userActive)
         {
            *pLicensed = true;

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

      // since the user is not already a named user, we need to either make them one
      // (by assigning them as an active user), or we've run out of spaces for the
      // license and auth should fail
      User newUser;
      newUser.username = username;
      newUser.locked = false;
      newUser.lastSignin = boost::posix_time::microsec_clock::universal_time();

      bool userActive = false;
      error = addUserToDatabase(lock, newUser, &userActive);
      if (error)
      {
         boost::this_thread::sleep(boost::posix_time::seconds(1));
         continue;
      }

      if (userActive)
      {
         syncNamedUsersState(lock);

         *pLicensed = true;
         return Success();
      }
   }

   return error;
}

bool shouldShowUserLicenseWarning()
{
   // if name user licensing is not enabled, we should not show the license warning bar
   if (activation::users() == 0)
      return false;

   // check to see if the number of active users is greater than the allowed amount
   size_t numActiveUsers = 0;
   Error error = getNumActiveUsers(&numActiveUsers,
                                   boost::posix_time::milliseconds(250));
   if (error)
   {
      LOG_DEBUG_MESSAGE("Could not determine if license bar should be shown - named user "
                         "licensing system temporarily unavailable: " + error.getMessage());
      return false;
   }

   return numActiveUsers > activation::users();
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
                                     "iv", iv,
                                     "payload", payload);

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
                                     "seq", seq,
                                     "uid", uid);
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
         }
      }
   }
}

core::Error initialize()
{
   if (load_balancer::isLoadBalanced())
      distributed_events::addServerDistributedEventHandler(handleDistributedEvent);

   return initializeNamedUsers();
}

} // namespace overlay

} // namespace handler
} // namespace auth
} // namespace server
} // namespace rstudio



