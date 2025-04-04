/*
 * CodeServer.cpp
 *
 * Copyright (C) 2024 by RStudio, PBC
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

#include <unordered_map>

#include <core/r_util/RSessionContext.hpp>
#include <server_core/sessions/SessionPidToContext.hpp>

#include <server/ServerObject.hpp>
#include <server/code_server/CodeServer.hpp>
#include <server/code_server/CodeServerDb.hpp>
#include <server/code_server/CodeServerRpc.hpp>
#include <server/session/ServerSessionProxy.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include <shared_core/FilePath.hpp>
#include <shared_core/system/Crypto.hpp>

#include <session/SessionWorkspaces.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace code_server {

namespace {
   
void handleStopSessionSuccessResponse(const rstudio::core::http::Response& err)
{
   LOG_DEBUG_MESSAGE("Request to Workspaces to terminate expired sessions returned successfully: " + err.body());
}

void writeErrorResponse(const core::Error& err)
{
   core::Error writeErr(err);
   writeErr.addOrUpdateProperty("description", "Request to Workspaces to terminate expired sessions failed");                           
   LOG_ERROR(writeErr);
}

void sendGetRequestToWorkspaces(const std::string& username, const std::string& url)
{
   core::r_util::SessionContext context(username, session::workspaces::workspacesSessionScope());
   std::string streamFile = r_util::sessionContextFile(context);
   FilePath streamPath = server_core::sessions::local_streams::streamPath(streamFile);

   // send http request asynchronously to the session
   boost::shared_ptr<core::http::LocalStreamAsyncClient> pClient(
    new core::http::LocalStreamAsyncClient(server::server()->ioContext(), streamPath));
   core::http::Request& sessionRequest = pClient->request();
   sessionRequest.setMethod("GET");
   sessionRequest.setUri(url);

   pClient->setConnectionRetryProfile(server::session_proxy::sessionRetryProfile(server::server()->ioContext(), context));

   // there's no handler for individual chunks so close the connection once we're done
   sessionRequest.setHeader("Connection", "close");

   pClient->execute(handleStopSessionSuccessResponse, writeErrorResponse);
}

core::Error terminateExpiredSessions(const std::unordered_map<std::string, std::vector<HeartbeatEntry>>& expiredEntries, const code_server::Product product)
{
   core::Error error = core::Success();

   // Loop through expired sessions
   // Requests to workspaces are sent one for each unique username
   // Removing from the database can be done all at once
   std::string idsToRemove;
   for (const auto& pair : expiredEntries)
   {
      const std::string& username = pair.first;
      const std::vector<HeartbeatEntry>& entries = pair.second;

      // Gather short session IDs for this user
      std::string sessionUrl = "/workspaces/shutdown_sessions?sessionIds=";
      for (const auto& entry : entries)
      {
         sessionUrl.append(entry.sessionId.substr(entry.sessionId.length() - 8) + ",");
         idsToRemove.append("'" + entry.sessionId + "',");
      }
      sessionUrl.pop_back(); // remove the trailing comma

      // Ask workspaces to terminate the sessions
      sendGetRequestToWorkspaces(username, sessionUrl);
   }
   idsToRemove.pop_back(); // remove the trailing comma

   // Finally, remove entries from database
   boost::shared_ptr<database::IConnection> dbConnection;
   code_server::getConnection(&dbConnection, "Remove idle sessions", product);
   return code_server::deleteMultipleSessionStates(idsToRemove, dbConnection, product);
}
} // anonymous namespace

bool checkSessionTimeouts(const boost::posix_time::minutes& timeout, const code_server::Product product)
{
   if (timeout.total_seconds() == 0)
   {
      LOG_INFO_MESSAGE("Disabling session timeout check because " + productName(product) + " session-timeout-kill-hours is 0");
      return false; // Should periodic command continue
   }

   boost::shared_ptr<database::IConnection> dbConnection;
   std::vector<HeartbeatEntry> entries;
   code_server::getConnection(&dbConnection, "get " + productName(product) + "session timeouts", product);
   core::Error error = code_server::getLastTimesSeen(entries, dbConnection, product);
   if (error)
   {
      error.addOrUpdateProperty("description", "Failed to get last seen times for " + productName(product) + " sessions");
      LOG_ERROR(error);
      return true; // Should periodic command continue
   }

   if (entries.empty())
   {
      LOG_DEBUG_MESSAGE(productName(product) + " session idle timeout check end: No sessions in database");
      return true; // Should periodic command continue
   }

   std::unordered_map<std::string, std::vector<HeartbeatEntry>> expiredEntriesByUsername;
   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   int expiredCount = 0;
   std::string timeoutStrInHours = std::to_string(timeout.total_seconds() / 3600.0);
   for (auto const& entry: entries)
   {         
      if (entry.lastSeen + timeout < now)
      {
         LOG_INFO_MESSAGE("Terminating " + productName(product) + " session " +
         entry.username + ":" + entry.sessionId + ". Last activity seen at " +
         date_time::format(entry.lastSeen, date_time::kIso8601Format) +
         " ( " + timeoutStrInHours + " hours ago).");
         expiredEntriesByUsername[entry.username].push_back(entry);
         expiredCount++;
      }
   }

   if (expiredEntriesByUsername.empty())
   {
      LOG_DEBUG_MESSAGE(productName(product) + " session idle timeout check end: 0/" + std::to_string(entries.size()) + " expired sessions");
      return true; // Should periodic command continue
   }

   LOG_DEBUG_MESSAGE(productName(product) + " session idle timeout check end:"+
   std::to_string(expiredCount) + "/" +std::to_string(entries.size()) + " expired sessions will be terminated");

   error = terminateExpiredSessions(expiredEntriesByUsername, product);
   if (error)
   {
      error.addOrUpdateProperty("description", "Failed to terminate expired " + productName(product) + " sessions");
      LOG_ERROR(error);
   }
   return true; // Should periodic command continue
}

/**
 * While this can be called directly, prefer to call the sendHeartbeatIfEnabled()
 * methods from the vscode and positron namespaces. Those functions will check 
 * the config files to determine if recording heartbeats is even necessary.
 */
Error insertSessionHeartbeat(const std::string& sessionId,
                             const std::string& username,
                             code_server::Product product)
{
   Error error = code_server::recordHeartbeatForSession(sessionId, username, product);
   if (error)
   {
      error.addOrUpdateProperty("description", "Failed to set monitoring for " + username + "'s " + productName(product) + " session (" + sessionId + ")");
      LOG_ERROR(error);
   }

   LOG_DEBUG_MESSAGE("Monitoring " + username + "'s " + productName(product) + " session (" + sessionId + ") for heartbeats");

   return Success();
}

Error sessionPassword(const std::string& sessionId,
                      const std::string& username,
                      std::string* pPassword)
{
   // we generate the password by combining the session identifier and username with some static magic
   // the "password" is then hashed into a token by salting the "password" with the session ID
   std::string sessionPassword = sessionId + username + ":2e41d0f11a264e3996242270eefc3cf4";
   std::vector<unsigned char> id;
   std::copy(sessionId.begin(), sessionId.end(), std::back_inserter(id));

   std::vector<unsigned char> hash;
   Error error = core::system::crypto::PBKDF2_HMAC_SHA256(sessionPassword, id, hash, 64);
   if (error)
   {
      error.addProperty("description",
                        "Could not calculate session hash for session " + sessionId);
      return error;
   }

   std::string encodedHash;
   error = core::system::crypto::base64Encode(hash, encodedHash);
   if (error)
   {
      error.addProperty("description",
                        "Could not calculate session hash for session " + sessionId);
      return error;
   }

   // Tokens in connection-token options in are limited to 0-9, a-z, A-Z, and - 
   std::replace( encodedHash.begin(), encodedHash.end(), '/', 's');
   std::replace( encodedHash.begin(), encodedHash.end(), '=', 'e');
   std::replace( encodedHash.begin(), encodedHash.end(), '+', 'x');
   std::replace( encodedHash.begin(), encodedHash.end(), '-', 'd');

   *pPassword = encodedHash;
   return Success();
}

Error getProfileDirForUser(const core::system::User& user, const std::vector<core::FilePath>& directories, FilePath* pFilePath)
{
   *pFilePath = FilePath(core::system::xdg::systemConfigDir());

   FilePath groupProfileDir;
   bool warningLogged = false;
   for (const FilePath& profileDir : directories)
   {
      if (profileDir.isDirectory())
      {
         // if the profileDir starts with '@' then it signifies a group name,
         // check if the current user is in that group
         if (profileDir.getFilename().at(0) == '@' && !warningLogged)
         {
            std::string groupName = profileDir.getFilename().substr(1);
            bool belongs = false;
            Error error = core::system::userBelongsToGroup(user, groupName, &belongs);
            if (error)
               LOG_ERROR(error);
            if (belongs)
            {
               if (groupProfileDir.isEmpty())
                  groupProfileDir = profileDir;
               else
               {
                  LOG_WARNING_MESSAGE("Multiple profile directories found for user " +
                                      user.getUsername() + ". Using the first one found: " + 
                                      groupProfileDir.getAbsolutePath());
                  warningLogged = true;
               }
            }
         }
         else if (profileDir.getFilename() == user.getUsername())
         {
            *pFilePath = profileDir;
            LOG_DEBUG_MESSAGE("Passing profile directory: " + pFilePath->getAbsolutePath() +
                             " for user " + user.getUsername());
            return Success();
         }
      }
   }
   
   // prefer group profile over default profile
   if (!groupProfileDir.isEmpty())
      *pFilePath = groupProfileDir;

   LOG_DEBUG_MESSAGE("Passing profile directory: " + pFilePath->getAbsolutePath() + " for user " +
                     user.getUsername());
   return Success();
}

core::Error initialize()
{
   session_rpc::addHttpProxyHandler(kHeartbeat, boost::bind(&code_server::handleHeartbeatRpc, _1, _2));
   session_rpc::addHttpProxyHandler(kWriteSessionState, boost::bind(&code_server::handleWriteStateRpc, _1, _2));
   session_rpc::addHttpProxyHandler(kGetLastSeen, boost::bind(&code_server::handleGetHeartbeatRpc, _1, _2));

   return core::Success();
}

} // namespace code_server
} // namespace server
} // namespace rstudio
