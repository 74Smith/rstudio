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
#include <server/auth/ServerAuthHandlerOverlay.hpp>

#include "../user_service/UserService.hpp"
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

#include <server/ServerObject.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server/session/SessionRefreshTokenManager.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace auth {
namespace handler {

// should be taken whenever user data is modified. 
boost::mutex s_mutex;

// tracks the last id of the last user modified so we can determine if cached user data might be stale
std::string s_userListUid;

// when licensed users > 0, updated periodically for license warnings - avoids extra DB queries during session start
std::atomic<size_t> s_cachedActiveUsersCount{0};

namespace {

Error getNumActiveUsers(const boost::shared_ptr<IConnection>& connection,
                        size_t* pNumActiveUsers)
{
   std::string expiration = getExpiredDateStr();

   size_t numActive = 0;
   bool dataReturned = false;

   LOG_DEBUG_MESSAGE("Retrieving active licensed user count - begin");

   std::string queryStr =
       "SELECT COUNT(*) FROM licensed_users WHERE locked = false AND "
       "last_sign_in > :exp";

   if (connection->driver() == Driver::Sqlite)
   {
      boost::replace_all(queryStr, "false", "0");
   }
   Query query = connection->query(queryStr)
                     .withInput(expiration);

   query.withOutput(numActive);


   Error error = connection->execute(query, &dataReturned);
   if (error)
      return error;

   if (!dataReturned)
   {
      return systemError(boost::system::errc::io_error,
                         "Database returned no count of licensed users",
                         ERROR_LOCATION);
   }

   LOG_DEBUG_MESSAGE("Retrieving active licensed user count - result: " +
                     std::to_string(numActive));

   *pNumActiveUsers = numActive;

   s_cachedActiveUsersCount.store(numActive);

   return Success();
}

} // anonymous namespace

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
   if (!server() || !server()->isRunning())
      return;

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

   auto onDistributedEventCompleted = [](const core::json::Value &) -> void {};
   auto onDistributedEventError = [](const Error& error) -> void
   {
      LOG_ERROR(error);
   };

   core::distributed_events::emitDistributedEventAsync(server()->ioContext(), kDistEvtTargetServer, kDistEvtTargetServer, event,
      onDistributedEventCompleted, onDistributedEventError);
}

/*
* @brief Sends a distributed event telling other reserver nodes to check the userListUid portion of the cookie and possibly reauthenticate users
* @param userNamesToInvalidate Any user names that this node has invalidated, that other nodes should also invalidate
*/
void syncNamedUsersState(const std::vector<std::string> & userNamesToInvalidate)
{
   if (!server() || !server()->isRunning())
      return;

   // create and send message to resync state with other nodes
   json::Object data;
   std::string curVal;

   {
      boost::unique_lock<boost::mutex> lock(s_mutex);

      data["uid"] = s_userListUid;
      curVal = s_userListUid;
   }

   std::string userNamesStr;
   if (!userNamesToInvalidate.empty())
   {
      json::Array jsonUserNamesToInvalidate;

      bool first = true;
      for(const auto & userName : userNamesToInvalidate)
      {
         jsonUserNamesToInvalidate.push_back(userName);
         if (!first)
            userNamesStr += ", ";
         userNamesStr += userName;
         first = false;
      }

      data["userNamesToInvalidate"] = jsonUserNamesToInvalidate;
   }

   LOG_DEBUG_MESSAGE("Sending distributed event with new user_list_id: " + curVal + " and invalid users: " + userNamesStr);

   DistributedEvent event(DistEvtSyncNamedUsers, data, "server");

   auto onDistributedEventCompleted = [](const core::json::Value &) -> void {};
   auto onDistributedEventError = [](const Error& error) -> void
   {
      LOG_ERROR(error);
   };

   core::distributed_events::emitDistributedEventAsync(server()->ioContext(), kDistEvtTargetServer, kDistEvtTargetServer, event,
      onDistributedEventCompleted, onDistributedEventError);
}

FilePath namedUsersFile()
{
   return getServerPathOption(kSharedStoragePath).completeChildPath("users");
}

FilePath namedUsersLockFile()
{
   return getServerPathOption(kSharedStoragePath).completeChildPath("users.lock");
}

Error writeUserLicenseFileToDatabase(const boost::shared_ptr<IConnection>& connection)
{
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
         Query query = connection->query(
            "INSERT INTO licensed_users (user_name, locked, last_sign_in, is_admin, email, posix_name, display_name, shadow, homedir) "
            "VALUES (:un, :locked, :lsi, :ia, '', :pn, :dn, '', '')")
               .withInput(user.username)
               .withInput(static_cast<int>(user.locked))
               .withInput(lastSignin)
               .withInput(static_cast<int>(false)) // is_admin is false for all importing users - this concept did not exist in 1.3
               .withInput(user.username)
               .withInput(user.username);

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

Error readLicenseMetaData(const boost::shared_ptr<IConnection>& connection, bool retry)
{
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
      // populate initial data, but only port to databse if user provisioning is not enabled
      if (namedUsersFile().exists() && !getServerBoolOption(kUserProvisioningEnabled))
      {
         // previous named users file exists - attempt to port it to the database
         Error error = writeUserLicenseFileToDatabase(connection);
         if (error)
            return error;
      }
      else
      {
         // no previous named users file exists - simply generate new metadata
         std::string newUserListUid = core::system::generateUuid(false);
         LOG_DEBUG_MESSAGE("Attempting to define a new userListUid: " + newUserListUid);

         Query metadataQuery = connection->query("INSERT INTO licensed_users_metadata (uid) SELECT (:uid) "
                                                    "WHERE NOT EXISTS (SELECT uid FROM licensed_users_metadata)")
               .withInput(newUserListUid);

         error = connection->execute(metadataQuery);
         if (error)
            return error;
         if (metadataQuery.getAffectedRows() == 1)
         {
            boost::unique_lock<boost::mutex> lock(s_mutex);

            s_userListUid = newUserListUid;
         }
         else // Someone else beat us to it so retry once - this might happen in a load balanced situation on a new database
         {
            LOG_DEBUG_MESSAGE("Retrying initial update of the userListUid - our attempt failed");
            if (retry)
               readLicenseMetaData(connection, false /* don't retry again */);
            else
               return systemError(boost::system::errc::state_not_recoverable,
                                  "Could not access or define a database userListUid - used for authenticating cookies",
                                  ERROR_LOCATION);
         }
      }
   }

   return Success();
}

Error updateLicenseMetaData(const boost::shared_ptr<IConnection>& connection)
{
   std::string newUid = core::system::generateUuid(false);

   Query query = connection->query("UPDATE licensed_users_metadata SET uid = :uid")
         .withInput(newUid);

   Error error = connection->execute(query);
   // If we failed to update it - someone else must have so just skip that but grab the current value
   if (!error)
   {
      if (query.getAffectedRows() == 1)
      {
         LOG_DEBUG_MESSAGE("Updated license meta - setting user list uid to " + newUid);

         boost::unique_lock<boost::mutex> lock(s_mutex);

         s_userListUid = newUid;
      }
      else
         LOG_DEBUG_MESSAGE("Updated license meta - did not update user-list-id - no rows updated");

      return Success();
   }

   return error;
}

Error initializeNamedUsers()
{
   boost::shared_ptr<IConnection> connection = server_core::database::getConnection();

   Error error = readLicenseMetaData(connection, true /* retry if our attempt to populate fails */);
   if (error)
      return error;

   Transaction transaction(connection);
   size_t numActiveUsers = 0;
   std::tie(numActiveUsers, error) = overlay::getActiveUserCount(connection);
   if (error)
      return error;
   transaction.commit();
         
   // ensure that there are not too many active users defined in the list
   // if so, log an error
   const unsigned int userLimit = activation::users();
   if (userLimit > 0)
   {
      if (numActiveUsers > userLimit)
         LOG_ERROR_MESSAGE("Active user limit exceeded by " + safe_convert::numberToString(numActiveUsers - userLimit) + ". "
                           "There are " + safe_convert::numberToString(numActiveUsers) + " active users "
                           "but license only supports a maximum of " + safe_convert::numberToString(userLimit) + 
                           ". Please contact your Posit account team to increase your user limit.");
      if (numActiveUsers == userLimit)
         LOG_WARNING_MESSAGE("Active user limit reached at " + safe_convert::numberToString(userLimit) + " users. "
                             "Please contact your Posit account team to increase your user limit.");                       

   }

   return Success();
}

namespace overlay {

Error userProvisioningEnabledError(const std::string& msg,
                                   const std::string& username,
                                   const ErrorLocation& location)
{
   Error error =  systemError(boost::system::errc::operation_not_permitted,
                              msg + " - user management operations must be performed through the Identity Provider when user provisioning is enabled",
                              ERROR_LOCATION);
   error.addProperty("user", username);
   return error;
}

bool isUserProvisioningEnabled()
{
   return getServerBoolOption(kUserProvisioningEnabled);
}

json::Array getLicensedUsers()
{
   if (activation::users() == 0)
      return json::Array();

   return getAllUsers();
}

std::string getUsernameDbColumnName()
{
   return "posix_name";
}

// The return value is added to the list of select columns and so must start with a "," if
// adding any additional columns.
std::string getOverlayUserColumns()
{
   return ", created, email";
}

void addOverlayUserValues(core::database::Row& row, json::Object& user)
{
   boost::posix_time::ptime createdTime;
   std::string createdStr = row.get<std::string>("created");
   std::string email = row.get<std::string>("email");
   if (!date_time::parseUtcTimeFromIso8601String(createdStr, &createdTime))
   {
      LOG_WARNING_MESSAGE("Failed to parsed database created value: " + createdStr);
      user["created"] = "<invalid-licensed-users-created-column>";
   }
   else
   {
      user["created"] = date_time::format(createdTime, date_time::kIso8601Format);
   }
   user["email"] = email;
}

database::Query addUsernameCheckToQuery(database::DatabaseConnection connection,
                                        const std::string& statement,
                                        const std::string& username)
{
   const auto queryString = statement + " WHERE (user_name = :un OR posix_name = :pn)";
   return connection->query(queryString)
         .withInput(username)
         .withInput(username);
}

Error lockUser(boost::asio::io_context& ioContext,
               const std::string& username,
               bool force)
{
   // If SCIM provisioning is enabled, we do not allow users to be locked via
   // rserver unless forced
   if (getServerBoolOption(kUserProvisioningEnabled))
   {
      // Allow if force is true or JIT registration is enabled
      bool canDeleteUser = force || getServerBoolOption(kUserProvisioningRegisterOnFirstLogin);
      if (canDeleteUser)
      {
         Error error = user_service::userServiceClient().lockUser(username);
         if (error)
            return error;
         return Success();
      } else {
         return userProvisioningEnabledError(
             "Cannot lock user without using --force", username, ERROR_LOCATION);
      }
   }

   {
      boost::shared_ptr<IConnection> connection;
      if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &connection))
      {
         return dbUnavailableError("Cannot lock user", username, ERROR_LOCATION);
      }

      LOG_DEBUG_MESSAGE("In lock user - locking: " + username);

      Transaction transaction(connection);

      std::string queryStr = "UPDATE licensed_users SET locked = true WHERE posix_name = :user";
      if (connection->driver() == Driver::Sqlite)
         boost::replace_all(queryStr, "true", "1");

      Query query = connection->query(queryStr)
            .withInput(username);

      Error error = connection->execute(query);
      if (error)
         return error;

      transaction.commit();

      // Update license metadata - we'll revalidate all cookies against the database. Any locked users will be invalidated
      error = updateLicenseMetaData(connection);
      if (error)
         return error;
      
      // Log for the admin and also update the cached active users to update any user warnings
      size_t numActiveUsers;
      error = getNumActiveUsers(connection, &numActiveUsers);
      if (error)
      {
         error.addProperty("description", "Database error occurred while determining active users");
      }
      else
         LOG_INFO_MESSAGE("After lock user - num active users is: " + std::to_string(numActiveUsers));
   }

   // After the connection has been returned, invalidate the user session and
   auth::handler::UserSession::invalidateUserSession(username);
   syncNamedUsersState(std::vector<std::string>{username});

   auto result = session::rpc_refresh::sessionRefreshTokenManager().deleteUserTokens(username);
   if (!result)
      LOG_ERROR(result.error());

   return Success();
}

Error unlockUser(boost::asio::io_context& ioContext,
                 const std::string& username,
                 bool force)
{
   // If SCIM provisioning is enabled, we do not allow users to be unlocked via
   // rserver unless forced
   if (getServerBoolOption(kUserProvisioningEnabled))
   {
      // Allow if force is true or JIT registration is enabled
      bool canDeleteUser = force || getServerBoolOption(kUserProvisioningRegisterOnFirstLogin);
      if (canDeleteUser)
      {
         Error error = user_service::userServiceClient().unlockUser(username);
         if (error)
            return error;
         return Success();
      } else {
         return userProvisioningEnabledError(
             "Cannot unlock user without using --force", username, ERROR_LOCATION);
      }
   }

   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &connection))
   {
      return dbUnavailableError("Cannot unlock user", username, ERROR_LOCATION);
   }

   Transaction transaction(connection);

   std::string queryStr = "UPDATE licensed_users SET locked = false WHERE posix_name = :user";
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
   std::tie(numActiveUsers, error) = getActiveUserCount(connection);
   if (error)
      return error;

   unsigned int userLimit = getNamedUserLimit();
   if (userLimit != 0 && numActiveUsers >= userLimit)
   {
      return systemError(boost::system::errc::operation_not_permitted,
                         "The maximum amount of users for the license has been reached. "
                            "Either lock more users to get under the limit and try again, "
                            "or purchase a license with a greater limit.",
                         ERROR_LOCATION);
   }

   transaction.commit();

   syncNamedUsersState(std::vector<std::string>{});

   return Success();
}

Error userExists(const boost::shared_ptr<IConnection>& connection,
                 const std::string& username,
                 bool* pExists)
{
   int userCount = 0;
   Query userQuery = connection->query("SELECT count(*) FROM licensed_users WHERE posix_name = :user")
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
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &connection))
   {
      LOG_ERROR(dbUnavailableError("Cannot determine if user is admin", username, ERROR_LOCATION));
      return false;
   }

   int isAdmin = 0;
   Query userQuery = connection->query("SELECT is_admin FROM licensed_users WHERE posix_name = :user")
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

bool isUserLocked(bool lockedColumn)
{
   return lockedColumn;
}

Error deleteUser(boost::asio::io_context& ioContext,
                 const std::string& username,
                 const bool force) {
   if (getServerBoolOption(kUserProvisioningEnabled))
   {
      // Allow if force is true or JIT registration is enabled
      bool canDeleteUser = force || getServerBoolOption(kUserProvisioningRegisterOnFirstLogin);
      if (canDeleteUser)
      {
         Error error = user_service::userServiceClient().deleteUser(username);
         if (error)
            return error;
         return Success();
      }
      else
      {
         return userProvisioningEnabledError(
             "Cannot delete user without using --force", username, ERROR_LOCATION);
      }
   }

   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &connection))
   {
      return dbUnavailableError("Cannot delete user", username, ERROR_LOCATION);
   }

   // check if user exists - if they don't just return a success they have already "been deleted"
   bool exists = true;
   Error error = userExists(connection, username, &exists);
   if (error)
   {
      return error;
   }

   if (!exists) {
      return systemError(boost::system::errc::operation_canceled,
                         "Could not delete user - " + username + " does not exist",
                         ERROR_LOCATION);
   }

   Transaction transaction(connection);
   
   // prevent deleting a user if the user is not locked
   int isLocked;
   std::string userId;
   Query query = connection->query("SELECT id, locked FROM licensed_users WHERE posix_name = :user")
         .withInput(username)
         .withOutput(userId)
         .withOutput(isLocked);

   error = connection->execute(query);
   if (error)
   {
      return error;
   }

   if (!isLocked) {
      return systemError(boost::system::errc::operation_not_permitted,
                     "Before deleting the user must be locked.",
                     ERROR_LOCATION); 
   }
   
   // delete vscode state
   query = connection->query("DELETE FROM vscode_state WHERE user_id = :userId")
      .withInput(userId);
   
   error = connection->execute(query);
   if (error)
   {
      return error;
   }

   // delete user record
   query = connection->query("DELETE FROM licensed_users WHERE id = :userId")
      .withInput(userId);

   error = connection->execute(query);
   if (error)
   {
      return error;
   } else {
      LOG_INFO_MESSAGE("Deleted user " + username);
   }

   transaction.commit();

   syncNamedUsersState(std::vector<std::string>{username});

   return Success();
}


Error setAdmin(boost::asio::io_context& ioContext,
               const std::string& username,
               bool isAdmin)
{
   // If SCIM provisioning is enabled, we only allow it if JIT is enabled
   if (getServerBoolOption(kUserProvisioningEnabled))
   {
      if (getServerBoolOption(kUserProvisioningRegisterOnFirstLogin))
      {
         Error error = user_service::userServiceClient().setAdmin(username, isAdmin);
         if (error)
            return error;
         return Success();
      }
      else
      {
         return userProvisioningEnabledError("Cannot set admin", username, ERROR_LOCATION);
      }
   }

   boost::shared_ptr<IConnection> connection;
   if (!server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &connection))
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

   std::string queryStr = "UPDATE licensed_users SET is_admin = " + isAdminStr + " WHERE posix_name = :user";

   Query query = connection->query(queryStr)
         .withInput(username);

   return connection->execute(query);
}

OverlayResult addUser(boost::asio::io_context& ioContext,
                      const std::string& username,
                      bool isAdmin)
{
   // if user provisioning is enabled, we do not allow users to be added via rserver
   if (getServerBoolOption(kUserProvisioningEnabled))
   {
      return std::make_tuple(
               userProvisioningEnabledError("Cannot add user", username, ERROR_LOCATION),
               true);
   }

   return std::make_tuple(Success(), false);
}

Error updateLastSignin(const boost::shared_ptr<IConnection>& connection,
                       const core::system::User& user)
{
   const std::string& username = user.getUsername();
   return user_service::userServiceClient().updateLastSignIn(
       username, boost::posix_time::microsec_clock::universal_time());
}

Error addUserToDatabase(const boost::shared_ptr<IConnection>& connection,
                        const system::User& user,
                        bool isAdmin)
{
   // if user provisioning is enabled, we do not allow users to be added via rserver
   if (getServerBoolOption(kUserProvisioningEnabled))
   {
      return userProvisioningEnabledError("Cannot add user", user.getUsername(), ERROR_LOCATION);
   }

   int locked = 0;
   Query insertQuery = connection->query(
      "INSERT INTO licensed_users (user_name, user_id, locked, last_sign_in, is_admin, email, posix_name, display_name, shadow, homedir) "
      "VALUES (:un, :ui, :lk, '', :ia, '', :pn, :dn, '', '')")
         .withInput(user.getUsername())
         .withInput(user.getUserId())
         .withInput(locked)
         .withInput(static_cast<int>(isAdmin))
         .withInput(user.getUsername())
         .withInput(user.getUsername());

   return connection->execute(insertQuery);
}

Error updateUser(const boost::shared_ptr<IConnection>& connection,
                 const system::User& user)
{
   LOG_DEBUG_MESSAGE("Updating user in database: " + user.getUsername());

   const std::string& username = user.getUsername();
   Query updateQuery = connection->query("UPDATE licensed_users SET posix_name = :pn, display_name = :dn WHERE user_id = :uid")
         .withInput(username)
         .withInput(username)
         .withInput(user.getUserId());

   Error error = connection->execute(updateQuery);
   if (error)
   {
      error.addProperty("description",
                        "Could not update user in database: " + user.getUsername());
      return error;
   }

   return Success();
}

Error checkForUninitializedUsername(const boost::shared_ptr<IConnection>& connection,
                                    Row& row,
                                    const system::User& user,
                                    std::string* pUsername)
{
   if (row.get_indicator(0) == soci::i_null)
   {
      Error error = updateUser(connection, user);
      if (error)
         return error;

      *pUsername = user.getUsername();
   }
   else
   {
      *pUsername = row.get<std::string>(0);
   }

   return Success();
}

bool canStaySignedIn()
{
   return getServerBoolOption(kAuthStaySignedIn);
}

int getCachedActiveUserCount()
{
   return s_cachedActiveUsersCount.load();
}

bool shouldShowUserLicenseWarning()
{
   // if name user licensing is not enabled, we should not show the license warning bar
   uint32_t licensedUserCt = activation::users();
   if (licensedUserCt == 0)
      return false;

   size_t numActiveUsers = 0;
   numActiveUsers = getCachedActiveUserCount();

   // We want to actually return the named user limit here, not the grace value.
   return numActiveUsers > licensedUserCt;
}

bool isUserListCookieValid(const std::string& cookieValue)
{
   std::string curUserListUid = getUserListCookieValue();

   if (boost::starts_with(cookieValue, curUserListUid))
      return true;

   LOG_DEBUG_MESSAGE("Found invalid user-list cookie: " + cookieValue + " checking database in case it changed - current value: " + curUserListUid);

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

   Error error = readLicenseMetaData(connection, false /* no retry required */);
   if (error)
   {
      error.addProperty("description", "Could not determine if user cookie is valid");
      LOG_ERROR(error);
      return true;
   }

   curUserListUid = getUserListCookieValue();
   LOG_DEBUG_MESSAGE("Refreshed cached userListUid. Checking " + cookieValue + " against " + curUserListUid);

   return boost::starts_with(cookieValue, curUserListUid);
}

std::string getUserListCookieValue()
{
   boost::unique_lock<boost::mutex> lock(s_mutex);
   return s_userListUid;
}

bool isUserActive(const boost::posix_time::ptime& lastSignin,
                  const std::string& username)
{
   auto now = boost::posix_time::microsec_clock::universal_time();
   auto year = boost::posix_time::time_duration(kHoursInOneYear, 0, 0);
   if (lastSignin == boost::posix_time::not_a_date_time)
   {
      // If the user has never signed in, they are not active
      return false;
   }
   else
      return (now - lastSignin < year);
}

ActiveUsersResult getActiveUserCount(boost::shared_ptr<IConnection> connection)
{
   if (!connection && !server_core::database::getConnection(boost::posix_time::seconds(server::options().dbConnectionTimeout()), &connection))
   {
      Error error = systemError(boost::system::errc::timed_out,
                            "Could not determine active user count - named user "
                               "licensing system temporarily unavailable",
                             ERROR_LOCATION);
      return std::make_tuple(0, error);
   }

   size_t numActiveUsers = 0;
   Error error = getNumActiveUsers(connection, &numActiveUsers);
   if (error)
   {
      error.addProperty("description", "Database error occurred while determining active users");
   }

   return std::make_tuple(numActiveUsers, error);
}

unsigned int getNamedUserLimit(int userLimit, bool strictEnforcement)
{
   if (userLimit == 0 || strictEnforcement)
   {
      // if the user limit is 0 (i.e. unlimited), or strict enforcement is enabled,
      // return the user limit as-is
      return userLimit;
   }
   else if (userLimit < 10) 
   {
      // if the user limit is less than 10, we double it to allow for a grace period
      // where users can be added without being locked out
      return userLimit * 2;
   }
   else
   {
      // otherwise, we only allow an overflow of 10 users
      return userLimit + 10;
   }
}

unsigned int getNamedUserLimit()
{
   return getNamedUserLimit(activation::users(), getServerBoolOption(kStrictUsersEnforcement));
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
      json::Array userNames;
      Error error = json::readObject(data,
                                     "uid", uid);
      if (!error)
         error = json::getOptionalParam(data, "userNamesToInvalidate", json::Array(), &userNames);
      if (error)
      {
         LOG_ERROR_MESSAGE("Could not synchronize named user state");
         LOG_ERROR(error);
      }
      else
      {
         {
            boost::unique_lock<boost::mutex> lock(s_mutex);
            s_userListUid = uid;
         }
         LOG_DEBUG_MESSAGE("Received new user-list-uid: " + uid + " from remote server - used to invalidate cookies. Invalidating: " + std::to_string(userNames.getSize()) + " users");
         for (json::Array::Iterator itr = userNames.begin(); itr != userNames.end(); ++itr)
         {
            json::Value val = *itr;
            if (val.isString())
            {
               std::string username = val.getString();
               LOG_DEBUG_MESSAGE("Invalidating user session for: " + username);
               auth::handler::UserSession::invalidateUserSession(username);
            }
         }
      }
      // Since one or more users were locked on a remote node, and their rpc cookies
      // removed from the database, need to clear the in-memory cache of cookies on this node.
      session::rpc_refresh::sessionRefreshTokenManager().clearCookieCache();

      // Calling this here to update the cached active user count and provide diagnostics
      size_t numActiveUsers;
      std::tie(numActiveUsers, error) = overlay::getActiveUserCount(nullptr);
      if (error)
         LOG_ERROR(error);
      else
         LOG_DEBUG_MESSAGE("Number of active users is now: " + std::to_string(numActiveUsers));
        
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

