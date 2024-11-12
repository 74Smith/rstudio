/*
 * PositronDb.cpp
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
#include <server/ServerOptions.hpp>
#include <server/code_server/CodeServerDb.hpp>
#include <server/positron/PositronDb.hpp>
#include <server_core/ServerDatabase.hpp>

using namespace rstudio::core;
using namespace rstudio::core::database;

namespace rstudio {
namespace server {
namespace positron {

Error getConnection(boost::shared_ptr<rstudio::core::database::IConnection>* pConnection,
                    const std::string& message)
{
   return code_server::getConnection(pConnection, message, code_server::Product::Positron);
}

// @todo Uncomment when/if Positron state is saved in the database
// core::Error selectState(const std::string& username,
//                         IndexedDbMap pDbMap,
//                         boost::shared_ptr<rstudio::core::database::IConnection> pConnection)
// {
//    return code_server::selectState(username, pDbMap, pConnection, code_server::Product::Positron);
// }

// @todo Uncomment when/if Positron state is saved in the database
// Error insertOrUpdateState(const std::string& username,
//                           const std::string& dbName,
//                           const std::string& dbContents,
//                           boost::shared_ptr<IConnection> pConnection)
// {
//    return code_server::insertOrUpdateState(username, dbName, dbContents, pConnection, code_server::Product::Positron);
// }

// @todo Uncomment when/if Positron state is saved in the database
// void cleanupStateForUser(const std::string& username,
//                          boost::shared_ptr<IConnection> pConnection)
// {
   // // @todo update cleanupStateForUser to use the positron struct before uncommenting
   // return code_server::cleanupStateForUser(username, pConnection, code_server::Product::Positron);
// }

Error selectSessionFolder(const std::string& sessionId,
                             std::string* pFolderUri,
                             boost::shared_ptr<IConnection> pConnection)
{
   return code_server::selectSessionFolder(sessionId, pFolderUri, pConnection, code_server::Product::Positron);
}

Error insertOrUpdateSessionFolder(const std::string& sessionId,
                                     const std::string& folderUri,
                                     boost::shared_ptr<IConnection> pConnection)
{
   return insertOrUpdateSessionFolder(sessionId, folderUri, pConnection, code_server::Product::Positron);
}

Error deleteSessionState(const std::string& sessionId,
                         boost::shared_ptr<IConnection> pConnection)
{
   return code_server::deleteSessionState(sessionId, pConnection, code_server::Product::Positron);
}

} // namespace positron
} // namespace server
} // namespace rstudio
