/*
 * VSCodeDb.cpp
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
#include <server/vscode/VSCodeDb.hpp>
#include <server_core/ServerDatabase.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace vscode {   

Error stateExists(const std::string& username,
                  const std::string& dbName,
                  boost::shared_ptr<IConnection> pConnection,
                  bool* pExists)
{
   Query query = pConnection->query(
      "SELECT db_contents FROM vscode_state "
      "WHERE user_id=(SELECT id FROM licensed_users WHERE user_name=:user) "
      "AND db_name=:db").withInput(username)
                        .withInput(dbName);
   return pConnection->execute(query, pExists);
}

Error updateState(const std::string& username,
                  const std::string& dbName,
                  const std::string& dbContents,
                  boost::shared_ptr<IConnection> pConnection)
{
   std::string time = date_time::format(boost::posix_time::second_clock::universal_time(),
                                        date_time::kIso8601Format);

   Query query = pConnection->query(
      "UPDATE vscode_state "
      "SET db_contents=:contents, last_updated=:time "
      "WHERE user_id=(SELECT id FROM licensed_users WHERE user_name=:user) "
      "AND db_name=:dbName").withInput(dbContents)
                            .withInput(time)
                            .withInput(username)
                            .withInput(dbName);
   Error error = pConnection->execute(query);
   if (error)
   {
      error.addProperty("description", "Updating VS Code state");
   }
   return error;
}

Error insertState(const std::string& username,
                  const std::string& dbName,
                  const std::string& dbContents,
                  boost::shared_ptr<IConnection> pConnection)
{
   std::string time = date_time::format(boost::posix_time::second_clock::universal_time(),
                                        date_time::kIso8601Format);
   Query query = pConnection->query(
      "INSERT INTO vscode_state (user_id, db_name, db_contents, last_updated) "
      "VALUES ((SELECT id FROM licensed_users "
      "WHERE user_name=:user), :dbName, :dbContents, :time)").withInput(username)
                                                             .withInput(dbName)
                                                             .withInput(dbContents)
                                                             .withInput(time);
   Error error = pConnection->execute(query);
   if (error)
   {
      error.addProperty("description", "Inserting VS Code state");
   }
   return error;
}

Error insertOrUpdateState(const std::string& username,
                          const std::string& dbName,
                          const std::string& dbContents,
                          boost::shared_ptr<IConnection> pConnection)
{
   bool dbExists;
   Error error = stateExists(username, dbName, pConnection, &dbExists);
   if (error)
      return error;
  
   if (dbExists)
      return updateState(username, dbName, dbContents, pConnection);
   else
      return insertState(username, dbName, dbContents, pConnection);
}

} // namespace vscode
} // namespace server
} // namespace rstudio
