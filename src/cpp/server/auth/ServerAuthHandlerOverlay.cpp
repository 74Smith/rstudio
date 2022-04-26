/*
 * ServerAuthHandlerOverlay.cpp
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

boost::mutex s_mutex;
std::string s_userListUid;

static constexpr unsigned int kHoursInOneYear = 365 * 24;

struct User
{
   std::string username;
   bool locked;
   boost::posix_time::ptime lastSignin;
};

// A note on below timeouts - calls to database::getConnection take a timeout parameter, which is
// used in the majority of cases. This is to prevent the possibility that a user-initiated action
// could hang indefinitely if all other database connections have hanged in some way. This should
// not happen and would indicate some sort of programmer error, but erroring out is always preferable
// to a hard lock.
//
// Timeouts are chosen in regards to how long an action can "acceptably" take. For example, sign in
// is one of the most important user-initiated actions, so we allow this to take quite awhile. In
// contrast, RPC calls are generally for fetching/setting fairly unimportant data, so we are more
// aggressive about timing these out so that the user-initiated action fails quickly enough to
// indicate some sort of (hopefully transient) issue. Some calls are very short (less than a full second),
// and these are generally for non-critical calls licensing calls for showing warnings and are called
// just before session initialization - we do not want to stall such pipelines any longer than necessary,
// so very short timeouts were chosen.

Error dbUnavailableError(const std::string& msg,
                         const std::string& username,
                         const ErrorLocation& location)
{
   Error error = systemError(
            boost::system::errc::resource_unavailable_try_again,
            msg + " - named user licensing system temporarily unavailable",
            location);
   error.addProperty("user", username);
   return error;
}

void onCookieRevoked(const std::string& cookie)
{
   // encrypt cookie using secure cookie key
   std::string iv;
   std::string encryptedCookie;
   core::system::crypto::encryptAndBase64Encode(cookie,
                                                core::http::secure_cookie::getKey(),
                                                iv,
                                                encryptedCookie);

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
   boost::unique_lock<boost::mutex> lock(s_mutex);

   // create and send message to resync state with other nodes
   json::Object data;
   data["uid"] = s_userListUid;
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

Error writeUserLicenseFileToDatabase(const boost::unique_lock<boost::mutex>& lock,
                                     const boost::shared_ptr<IConnection>& connection)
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

      Transaction transaction(connection);

      // first, write users to database
      for (const User& user : users)
      {
         std::string lastSignin = date_time::format(user.lastSignin, date_time::kIso8601Format);
         Query query = connection->query("INSERT INTO licensed_users (user_name, locked, last_sign_in, is_admin) VALUES (:un, :locked, :lsi, :ia)")
               .withInput(user.username)
               .withInput(static_cast<int>(user.locked))
               .withInput(lastSignin)
               .withInput(static_cast<int>(false)); // is_admin is false for all importing users - this concept did not exist in 1.3

         error = connection->execute(query);
         if (error)
            return error;
      }

      // then, write database metadata
      Query query = connection->query("INSERT INTO licensed_users_metadata (uid) VALUES (:uid)")
            .withInput(s_userListUid);

      error = connection->execute(query);
      if (error)
         return error;

      // finally, rename the file to a backup to ensure we don't attempt to port it over again in the future
      // but also keep it around so that admins can access it if something went wrong
      //
      // we do not consider this a hard error, as the data will not be reimported
      // (data is only imported if the db is empty)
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
         LOG_ERROR(error);
      }

      transaction.commit();
      return Success();
   }

   return systemError(boost::system::errc::resource_unavailable_try_again,
                      "Could not get exclusive lock to named users file: " +
                         namedUsersLockFile().getAbsolutePath(),
                      ERROR_LOCATION);
}

Error readLicenseMetaData(const boost::unique_lock<boost::mutex>& lock,
                          const boost::shared_ptr<IConnection>& connection)
{
   BOOST_ASSERT(lock.owns_lock());

   Query query = connection->query("SELECT uid FROM licensed_users_metadata")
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
      if (namedUsersFile().exists())
      {
         // previous named users file exists - attempt to port it to the database
         Error error = writeUserLicenseFileToDatabase(lock, connection);
         if (error)
            return error;
      }
      else
      {
         // no previous named users file exists - simply generate new metadata
         s_userListUid = core::system::generateUuid(false);

         Query metadataQuery = connection->query("INSERT INTO licensed_users_metadata (uid) SELECT (:uid) "
                                                    "WHERE NOT EXISTS (SELECT uid FROM licensed_users_metadata)")
               .withInput(s_userListUid);

         error = connection->execute(metadataQuery);
         if (error)
            return error;
      }
   }

   return Success();
}

std::string getExpiredDateStr()
{
   boost::posix_time::ptime oneYearAgo = boost::posix_time::microsec_clock::universal_time() -
         boost::posix_time::time_duration(kHoursInOneYear, 0, 0);
   return date_time::format(oneYearAgo, date_time::kIso8601Format);
}

Error getNumActiveUsers(const boost::shared_ptr<IConnection>& connection,
                        size_t* pNumActiveUsers)
{
   std::string expiration = getExpiredDateStr();

   size_t numActive = 0;
   bool dataReturned = false;

   std::string queryStr = "SELECT count(*) FROM licensed_users WHERE locked = false AND last_sign_in > :exp";
   if (connection->driver() == Driver::Sqlite)
      boost::replace_all(queryStr, "false", "0");

   Query query = connection->query(queryStr)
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

Error updateLicenseMetaData(const boost::unique_lock<boost::mutex>& lock,
                            const boost::shared_ptr<IConnection>& connection)
{
   BOOST_ASSERT(lock.owns_lock());
   std::string newUid = core::system::generateUuid(false);

   Query query = connection->query("UPDATE licensed_users_metadata SET uid = :uid")
         .withInput(newUid);

   Error error = connection->execute(query);
   if (!error)
      s_userListUid = newUid;

   return error;
}

Error lockOldestUsers(const boost::unique_lock<boost::mutex>& lock,
                      const boost::shared_ptr<IConnection>& connection,
                      uint32_t numUsers)
{
   std::string expiration = getExpiredDateStr();

   std::string queryStr = "UPDATE licensed_users SET locked = true "
                          "WHERE user_name in "
                             "(SELECT user_name FROM licensed_users WHERE locked = false AND last_sign_in > :exp "
                             "ORDER BY last_sign_in ASC LIMIT :num)";
   if (connection->driver() == Driver::Sqlite)
   {
      boost::replace_all(queryStr, "true", "1");
      boost::replace_all(queryStr, "false", "0");
   }

   Query query = connection->query(queryStr)
         .withInput(expiration)
         .withInput(numUsers);

   Error error = connection->execute(query);
   if (error)
      return error;

   return updateLicenseMetaData(lock, connection);
}

Error initializeNamedUsers()
{
   boost::shared_ptr<IConnection> connection = server_core::database::getConnection();
   boost::unique_lock<boost::mutex> lock(s_mutex);

   Error error = readLicenseMetaData(lock, connection);
   if (error)
      return error;

   // ensure that there are not too many active users defined in the list
   // if so, we need to forcefully lock some of the users
   for (int i = 0; i < 3; ++i)
   {
      uint32_t users = activation::users();
      if (users > 0)
      {
         Transaction transaction(connection);

         size_t numActiveUsers = 0;
         error = getNumActiveUsers(connection, &numActiveUsers);
         if (error)
            return error;

         if (numActiveUsers > users * 2)
         {
            LOG_ERROR_MESSAGE("Found " + safe_convert::numberToString(numActiveUsers) + " users "
                              "in named users database table, but license only supports a maximum of " +
                              safe_convert::numberToString(users) + " - forcefully locking some "
                              "users to get to the limit");

            uint32_t numUsersToLock = numActiveUsers - (users * 2);
            error = lockOldestUsers(lock, connection, numUsersToLock);
            if (error)
               continue;
         }

         transaction.commit();
         return Success();
      }
   }

   error.addProperty("description",
                     "Could not fix user table after 3 tries - try again later (database contention may be high)");
   return error;
}

namespace overlay {

unsigned int getActiveUserCount()
{
   if (activation::users() == 0)
      return 0;

   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(5), &connection))
   {
      LOG_ERROR(systemError(boost::system::errc::timed_out,
                            "Could not determine active user count - named user "
                               "licensing system temporarily unavailable",
                             ERROR_LOCATION));
      return 0;
   }

   size_t numActiveUsers = 0;
   Error error = getNumActiveUsers(connection, &numActiveUsers);
   if (error)
   {
      error.addProperty("description", "Database error occurred while determining active users");
      LOG_ERROR(error);
   }

   return numActiveUsers;
}

bool isUserActive(const std::string& lastSignin)
{
   boost::posix_time::ptime lastSigninTime;
   date_time::parseUtcTimeFromIso8601String(lastSignin, &lastSigninTime);
   return (boost::posix_time::microsec_clock::universal_time() - lastSigninTime <
           boost::posix_time::time_duration(kHoursInOneYear, 0, 0));
}

json::Array getLicensedUsers()
{
   if (activation::users() == 0)
      return json::Array();

   return getAllUsers();
}

json::Array getAllUsers()
{
   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(5), &connection))
   {
      LOG_ERROR_MESSAGE("Could not get licensed users - "
                        "timed out while attempting to get database connection");
      return json::Array();
   }

   Rowset rows;
   Query query = connection->query("SELECT user_name, locked, last_sign_in, is_admin FROM licensed_users");
   Error error = connection->execute(query, rows);
   if (error)
   {
      error.addProperty("description",
                        "Could not get licensed users due to database error");
      LOG_ERROR(error);
   }

   json::Array licensedUsers;
   for (RowsetIterator it = rows.begin(); it != rows.end(); ++it)
   {
      Row& row = *it;
      std::string username = row.get<std::string>(0);
      bool locked = static_cast<bool>(row.get<int>(1));
      std::string lastSignin = row.get<std::string>(2);
      bool isAdmin = static_cast<bool>(row.get<int>(3));

      std::string status;
      if (locked)
         status = "Locked";
      else
         status = isUserActive(lastSignin) ? "Active" : "Inactive";

      json::Object user;
      user["username"] = username;
      user["status"] = status;
      user["isAdmin"] = isAdmin;

      licensedUsers.push_back(user);
   }

   return licensedUsers;
}

Error lockUser(boost::asio::io_service& ioService,
               const std::string& username)
{
   if (activation::users() == 0)
      return Success();

   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(5), &connection))
   {
      return dbUnavailableError("Cannot lock user", username, ERROR_LOCATION);
   }

   boost::unique_lock<boost::mutex> lock(s_mutex);

   Transaction transaction(connection);

   std::string queryStr = "UPDATE licensed_users SET locked = true WHERE user_name = :user";
   if (connection->driver() == Driver::Sqlite)
      boost::replace_all(queryStr, "true", "1");

   Query query = connection->query(queryStr)
         .withInput(username);

   Error error = connection->execute(query);
   if (error)
      return error;

   // update license metadata - this will cause
   // existing users that are signed in to be required to sign back in to
   // ensure that they are not locked out
   error = updateLicenseMetaData(lock, connection);
   if (error)
      return error;

   transaction.commit();

   // post to the io service to sync user state on next loop
   // this has to be posted or for some reason, this distributed event
   // connection will block the thread (some weird interaction between
   // the handler this is running on and the blocking http sender)
   ioService.post(syncNamedUsersState);

   return Success();
}

Error unlockUser(boost::asio::io_service& ioService,
                 const std::string& username)
{
   if (activation::users() == 0)
      return Success();

   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(5), &connection))
   {
      return dbUnavailableError("Cannot unlock user", username, ERROR_LOCATION);
   }

   boost::unique_lock<boost::mutex> lock(s_mutex);

   Transaction transaction(connection);

   std::string queryStr = "UPDATE licensed_users SET locked = false WHERE user_name = :user";
   if (connection->driver() == Driver::Sqlite)
      boost::replace_all(queryStr, "false", "0");

   Query query = connection->query(queryStr)
         .withInput(username);

   Error error = connection->execute(query);
   if (error)
      return error;

   // we can only unlock a user if it wouldn't put us over the active user limit,
   // so ensure that the count is within the license limit - if not, we need
   // to abort the transaction
   size_t numActiveUsers = 0;
   error = getNumActiveUsers(connection, &numActiveUsers);
   if (error)
      return error;

   if (numActiveUsers > activation::users() * 2)
   {
      return systemError(boost::system::errc::operation_not_permitted,
                         "The maximum amount of users for the license has been reached. "
                            "Either lock more users to get under the limit and try again, "
                            "or purchase a license with a greater limit.",
                         ERROR_LOCATION);
   }

   transaction.commit();

   // post to the io service to sync user state on next loop
   // this has to be posted or for some reason, this distributed event
   // connection will block the thread (some weird interaction between
   // the handler this is running on and the blocking http sender)
   ioService.post(syncNamedUsersState);

   return Success();
}

Error userExists(const boost::shared_ptr<IConnection>& connection,
                 const std::string& username,
                 bool* pExists)
{
   int userCount = 0;
   Query userQuery = connection->query("SELECT count(*) FROM licensed_users WHERE user_name = :user")
         .withInput(username)
         .withOutput(userCount);

   Error error = connection->execute(userQuery);
   if (error)
      return error;

   *pExists = userCount != 0;
   return Success();
}

bool isUserAdmin(const std::string& username)
{
   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(5), &connection))
   {
      LOG_ERROR(dbUnavailableError("Cannot determine if user is admin", username, ERROR_LOCATION));
      return false;
   }

   int isAdmin = 0;
   Query userQuery = connection->query("SELECT is_admin FROM licensed_users WHERE user_name = :user")
         .withInput(username)
         .withOutput(isAdmin);

   Error error = connection->execute(userQuery);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return static_cast<bool>(isAdmin);
}

Error setAdmin(rstudio_boost::asio::io_service &ioService,
               const std::string& username,
               bool isAdmin)
{
   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(5), &connection))
   {
      return dbUnavailableError("Cannot update user admin property", username, ERROR_LOCATION);
   }

   bool exists = false;
   Error error = userExists(connection, username, &exists);
   if (error)
      return error;

   if (!exists)
   {
      return systemError(boost::system::errc::operation_canceled,
                         "Could not update admin property - user does not exist",
                         ERROR_LOCATION);
   }

   std::string isAdminStr;
   if (isAdmin)
      isAdminStr = connection->driver() == Driver::Sqlite ? "1" : "true";
   else
      isAdminStr = connection->driver() == Driver::Sqlite ? "0" : "false";

   std::string queryStr = "UPDATE licensed_users SET is_admin = " + isAdminStr + " WHERE user_name = :user";

   Query query = connection->query(queryStr)
         .withInput(username);

   return connection->execute(query);
}

Error updateLastSignin(const boost::shared_ptr<IConnection>& connection,
                       const std::string& username)
{
   std::string currentTime = date_time::format(boost::posix_time::microsec_clock::universal_time(),
                                               date_time::kIso8601Format);
   Query updateSignin =
         connection->query("UPDATE licensed_users SET last_sign_in = :val WHERE user_name = :user")
            .withInput(currentTime)
            .withInput(username);

   return connection->execute(updateSignin);
}

bool canStaySignedIn()
{
   return getServerBoolOption(kAuthStaySignedIn);
}

Error isUserLicensed(const std::string& username,
                     bool isAdmin,
                     bool* pLicensed)
{
   // if named user licensing is not enabled, forcibly store the user in the database
   // this is done for administrative purposes (we still want to be able to see which users are using the product)
   bool forceStoreUser = activation::users() == 0;

   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(10), &connection))
   {
      return dbUnavailableError("Cannot check user license state", username, ERROR_LOCATION);
   }

   // check to see if the user is in the list of named users
   boost::tuple<std::string, int, std::string> userTuple;
   Query query = connection->query("SELECT user_name, locked, last_sign_in FROM licensed_users WHERE user_name = :user")
         .withInput(username)
         .withOutput(userTuple);

   bool dataReturned = false;
   Error error = connection->execute(query, &dataReturned);
   if (error)
      return error;

   // if the user is already a named user, then they are licensed as long as they
   // have been active within the year - otherwise, we need to attempt to reactivate
   // them, which is only possible if we are under the active user limit
   if (dataReturned)
   {
      // if the user is a locked user, they should not be allowed to sign in
      bool locked = static_cast<bool>(userTuple.get<1>());
      if (locked)
      {
         *pLicensed = false;
         return Success();
      }

      std::string lastSignin = userTuple.get<2>();
      bool isActive = isUserActive(lastSignin);
      if (isActive)
      {
         *pLicensed = true;

         error = updateLastSignin(connection, username);
         if (error)
         {
            // we do not consider this update to be a hard failure, so simply log it
            // this is because the user has to be inactive for an entire year for this
            // to count against them, so no need to prevent them from signing in over this
            error.addProperty("description",
                              "Could not update last sign in time for user: " + username);
            LOG_ERROR(error);
         }

         return Success();
      }
      else
      {
         // user is not active, meaning they haven't signed in for over a year
         // attempt to making them active again by updating their signin time
         // and checking to make sure this doesn't cause us to go over user limit
         Transaction transaction(connection);

         error = updateLastSignin(connection, username);
         if (error)
         {
            // since we're trying to reactivate an old user, consider this a hard failure
            // as we could not be able to enforce the user limit if we allowed this sign
            // in to proceed
            error.addProperty("description",
                              "Could not reactivate user: " + username);
            return error;
         }

         size_t numActiveUsers = 0;
         error = getNumActiveUsers(connection, &numActiveUsers);
         if (error)
            return error;

         if (!forceStoreUser && (numActiveUsers > activation::users() * 2))
         {
            // no more room for this user to be reactivated
            *pLicensed = false;
            return Success();
         }
         else
         {
            // there was room for this user, so let them sign in
            transaction.commit();
            *pLicensed = true;
            return Success();
         }
      }
   }
   else
   {
      // since the user is not already a named user, we need to either make them one
      // (by assigning them as an active user), or we've run out of spaces for the
      // license and auth should fail
      Transaction transaction(connection);

      std::string currentTime = date_time::format(boost::posix_time::microsec_clock::universal_time(),
                                                  date_time::kIso8601Format);
      int locked = 0;
      Query insertQuery = connection->query("INSERT INTO licensed_users (user_name, locked, last_sign_in, is_admin) VALUES (:un, :lk, :ls, :ia)")
            .withInput(username)
            .withInput(locked)
            .withInput(currentTime)
            .withInput(static_cast<int>(isAdmin));

      error = connection->execute(insertQuery);
      if (error)
      {
         // if we cannot insert the user into the database, we count this as a hard failure
         error.addProperty("description",
                           "Could not add user to database: " + username);
         return error;
      }

      size_t numActiveUsers = 0;
      error = getNumActiveUsers(connection, &numActiveUsers);
      if (error)
         return error;

      if (!forceStoreUser && (numActiveUsers > activation::users() * 2))
      {
         // no more space for this user, so don't let them sign in
         *pLicensed = false;
         return Success();
      }

      // added successfully, and there's space for the user
      transaction.commit();
      *pLicensed = true;
      return Success();
   }
}

Error addUser(rstudio_boost::asio::io_service& ioService,
              const std::string& username,
              bool isAdmin)
{
   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(5), &connection))
   {
      return dbUnavailableError("Cannot add user", username, ERROR_LOCATION);
   }

   // check if user already exists - if they do, there's nothing for us to do
   bool exists = false;
   Error error = userExists(connection, username, &exists);
   if (error)
      return error;

   if (!exists)
   {
      // user doesn't exist - check to see if we can add them
      bool isLicensed;
      Error error = isUserLicensed(username, isAdmin, &isLicensed);
      if (error)
      {
         return error;
      }

      if (!isLicensed)
      {
         return systemError(boost::system::errc::operation_canceled,
                            "Could not add user - there are not enough free slots for this license",
                            ERROR_LOCATION);
      }

      return Success();
   }
   else
   {
      return systemError(boost::system::errc::operation_canceled,
                         "Could not add user - user already exists",
                         ERROR_LOCATION);
   }
}

Error isUserLicensed(const std::string& username,
                     bool* pLicensed)
{
   Error error = isUserLicensed(username, false, pLicensed);
   if (activation::users() == 0)
   {
      if (error)
      {
         LOG_ERROR(error);
      }

      // when named user licensing is disabled, all users can sign in
      // there is no limit on active users, so swallow the result of
      // the licensing check
      *pLicensed = true;
      return Success();
   }
   else
   {
      if (!*pLicensed)
      {
         LOG_WARNING_MESSAGE("User '" + username + "' is locked or there is no license available");
      }
      // named user licensing is in place, so forward the result
      // of the licensing check
      return error;
   }
}

bool shouldShowUserLicenseWarning()
{
   // if name user licensing is not enabled, we should not show the license warning bar
   if (activation::users() == 0)
      return false;

   // check to see if the number of active users is greater than the allowed amount
   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::milliseconds(250), &connection))
   {
      LOG_DEBUG_MESSAGE("Could not determine if license bar should be shown - "
                         "could not get database connection");
      return false;
   }

   size_t numActiveUsers = 0;
   Error error = getNumActiveUsers(connection, &numActiveUsers);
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

   boost::unique_lock<boost::mutex> lock(s_mutex);

   if (boost::starts_with(cookieValue, s_userListUid))
      return true;

   // the user list uid did not match - it is possible that our cached value
   // is stale with respect to the database, so ensure that is not the case
   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::milliseconds(100), &connection))
   {
      // could not get a database connection in a reasonable time - this means the user may or may not
      // be locked - it's not the end of the world if they get temporary access while they are locked,
      // so we let them through instead of denying them
      LOG_DEBUG_MESSAGE("Could not determine if user cookie is valid - named user "
                        "licensing system temporarily unavailable");
      return true;
   }

   Error error = readLicenseMetaData(lock, connection);
   if (error)
   {
      error.addProperty("description", "Could not determine if user cookie is valid");
      LOG_ERROR(error);
      return true;
   }

   return boost::starts_with(cookieValue, s_userListUid);
}

std::string getUserListCookieValue()
{
   boost::unique_lock<boost::mutex> lock(s_mutex);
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
      error = core::system::crypto::decryptAndBase64Decode(
               payload, core::http::secure_cookie::getKey(), iv, cookie);

      if (error)
      {
         LOG_ERROR(error);
         return;
      }

      rstudio::server::auth::handler::applyRemoteRevokedCookie(cookie);
   }
   else if (event.type() == DistEvtSyncNamedUsers)
   {
      json::Object data = event.data();

      std::string uid;
      json::Array users;
      Error error = json::readObject(data,
                                     "uid", uid);
      if (error)
      {
         LOG_ERROR_MESSAGE("Could not synchronize named user state");
         LOG_ERROR(error);
      }
      else
      {
         boost::unique_lock<boost::mutex> lock(s_mutex);
         s_userListUid = uid;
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



