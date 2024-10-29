/*
 * CodeServerDb.cpp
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

#include <core/DateTime.hpp>
#include <server/code_server/CodeServerDb.hpp>
#include <server/ServerOptions.hpp>
#include <server_core/ServerDatabase.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace code_server {

// Abstraction shared between VS Code and Positron.
// Consider both products' usage before editing
Error getConnection(boost::shared_ptr<rstudio::core::database::IConnection>* pConnection,
                    const std::string& message,
                    const CodeServerProduct& product)
{
   if (!server_core::database::getConnection(
         boost::posix_time::seconds(server::options().dbConnectionTimeout()), pConnection))
   {
      LOG_DEBUG_MESSAGE(product.name + " verify connection failed");
      return Error(boost::system::errc::timed_out, 
                   "Timeout occured while trying to connect to database: " + message,
                   ERROR_LOCATION);
   }
   return Success();
}

// Abstraction shared between VS Code and Positron.
// Consider both products' usage before editing
core::Error selectState(const std::string& username,
                        IndexedDbMap pDbMap,
                        boost::shared_ptr<rstudio::core::database::IConnection> pConnection,
                        const CodeServerProduct& product)
{
   Query query = pConnection->query(
      "SELECT user_id, db_name, db_contents FROM :productPrefix_state "
      "WHERE user_id=(SELECT id FROM licensed_users WHERE user_name=:user OR posix_name=:user LIMIT 1)"
      "ORDER BY last_updated DESC LIMIT 15").withInput(username, "user")
                                            .withInput(product.prefix, "productPrefix");
   Rowset rows;
   Error error = pConnection->execute(query, rows);
   if (error)
   {
      error.addProperty("description", "Selecting " + product.name + " state");
      return error;
   }
   for (RowsetIterator it = rows.begin(); it != rows.end(); ++it)
   {
      if (it->get_indicator("user_id") != soci::i_ok)
         continue;
      if (it->get_indicator("db_name") == soci::i_ok)
      {
         pDbMap->insert(std::make_pair(it->get<std::string>("db_name"),
                                       it->get<std::string>("db_contents")));
      }
   }
   return error;
}

// Abstraction shared between VS Code and Positron.
// Consider both products' usage before editing
Error insertOrUpdateState(const std::string& username,
                          const std::string& dbName,
                          const std::string& dbContents,
                          boost::shared_ptr<IConnection> pConnection,
                          const CodeServerProduct& product)
{
   if (dbContents.empty())
   {
      Query query = pConnection->query(
         "DELETE FROM :productPrefix_state "
         "WHERE user_id=(SELECT id FROM licensed_users WHERE user_name=:user OR posix_name=:user LIMIT 1) AND "
         "db_name=:dbName").withInput(username, "user")
                           .withInput(dbName, "dbName")
                           .withInput(product.prefix, "productPrefix");
      return pConnection->execute(query);
   }
   // We've seen an IdP change a user's username, which changes the username provided by the RPC
   // that we're using here. In case that happens, try matching the licensed_users' posix_name,
   // but only accept either the user_name, or posix_name -- not both.
   // If the username provided by the RPC doesn't match either name, then reject the query entirely.
   Query query = pConnection->query(
      "INSERT INTO :productPrefix_state (user_id, db_name, db_contents) "
      "VALUES ((SELECT id FROM licensed_users WHERE user_name=:user OR posix_name=:user LIMIT 1), :dbName, :dbContents) "
      "ON CONFLICT(user_id, db_name) DO UPDATE "
      "SET db_contents=:dbContents, last_updated=CURRENT_TIMESTAMP").withInput(username, "user")
                                                                    .withInput(dbName, "dbName")
                                                                    .withInput(dbContents, "dbContents")
                                                                    .withInput(product.prefix, "productPrefix");
   return pConnection->execute(query);
}


void cleanupStateForUser(const std::string& username,
                         boost::shared_ptr<IConnection> pConnection,
                         const CodeServerProduct& product)
{
   // For vscode-* databases. Also applies to positron-* databases:
   // Delete all state databases older than 30 days and limit the total number of records stored in
   // vscode_state to 15 per user. Delete records based on last_updated timestamp, but never delete
   // the records for: vscode-web-db, vscode-web-state-db-global, vscode-web-state-db-empty-window
   // The use of '12' instead of '15' in the following query is intentional due to the exclsuion
   // of these three databases: 15 - 3 = 12.

   std::string dateString = pConnection->driver() == Driver::Sqlite ?
                            "date('now', '-30 days')" : "CURRENT_TIMESTAMP - INTERVAL '30 days'";

   Query query = pConnection->query(
      "WITH ranked_records AS ( "
         "SELECT *, "
            "ROW_NUMBER() OVER (PARTITION BY user_id ORDER BY last_updated DESC) AS row_num "
         "FROM :productPrefix_state "
         "WHERE user_id=(SELECT id FROM licensed_users WHERE user_name=:user OR posix_name=:user LIMIT 1) AND "
         "db_name NOT IN (':productPrefix-web-db', ':productPrefix-web-state-db-global', ':productPrefix-web-state-db-empty-window')), "
      "old_records AS ( "
         "SELECT id "
         "FROM ranked_records "
         "WHERE row_num > 12 OR last_updated < " + dateString + ") "
      "DELETE FROM :productPrefix_state "
      "WHERE id IN (SELECT id FROM old_records)").withInput(username, "user")
                                                 .withInput(product.prefix, "productPrefix");

   Error error = pConnection->execute(query);
   if (error)
   {
      error.addProperty("description", "Deleting " + product.name + " state for user: " + username);
      LOG_ERROR(error);
   }
   else
   {
      LOG_DEBUG_MESSAGE("Deleted " + std::to_string(query.getAffectedRows()) +
                        product.name + " state records for user: " + username);
   }
}

// Abstraction shared between VS Code and Positron.
// Consider both products' usage before editing
Error selectSessionFolder(const std::string& sessionId,
                             std::string* pFolderUri,
                             boost::shared_ptr<IConnection> pConnection,
                             const CodeServerProduct& product)
{
   Query query = pConnection->query(
      "SELECT last_opened_folder FROM :productPrefix_session_state "
      "WHERE session_id=:session_id").withInput(sessionId)
                                     .withInput(product.prefix, "productPrefix");
   Rowset rows;
   Error error = pConnection->execute(query, rows);
   if (error)
   {
      error.addProperty("description", "Selecting " + product.name + " session folder URI");
      return error;
   }
   RowsetIterator iter = rows.begin();
   if (iter != rows.end())
   {
      // check if type of iter is string
      *pFolderUri = getRowStringValue(*iter, "last_opened_folder");
   }
   return Success();
}

// Abstraction shared between VS Code and Positron.
// Consider both products' usage before editing
Error insertOrUpdateSessionFolder(const std::string& sessionId,
                                  const std::string& folderUri,
                                  boost::shared_ptr<IConnection> pConnection,
                                  const CodeServerProduct& product)
{
   Query query = pConnection->query(
      "INSERT INTO :productPrefix_session_state "
      "VALUES (:session_id, :last_opened_folder) "
      "ON CONFLICT(session_id) DO UPDATE "
      "SET last_opened_folder=:last_opened_folder").withInput(sessionId, "session_id")
                                                   .withInput(folderUri, "last_opened_folder")
                                                   .withInput(product.prefix, "productPrefix");

   Error error = pConnection->execute(query);
   if (error)
   {
      error.addProperty("description", "Updating " + product.name + " session folder URI to " + folderUri);
   }
   return error;
}

// Abstraction shared between VS Code and Positron.
// Consider both products' usage before editing
Error deleteSessionState(const std::string& sessionId,
                         boost::shared_ptr<IConnection> pConnection,
                         const CodeServerProduct& product)
{
   Query query = pConnection->query(
      "DELETE FROM :productPrefix_session_state "
      "WHERE session_id=:session_id").withInput(sessionId)
                                     .withInput(product.prefix, "productPrefix");
   return pConnection->execute(query);
}

} // namespace code_server
} // namespace server
} // namespace rstudio
