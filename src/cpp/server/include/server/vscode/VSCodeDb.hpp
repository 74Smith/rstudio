/*
 * VSCodeDb.hpp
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

#ifndef SERVER_VSCODE_DB_HPP
#define SERVER_VSCODE_DB_HPP

#include <core/Database.hpp>
#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace vscode {

typedef boost::shared_ptr<std::map<std::string, std::string>> IndexedDbMap;

core::Error getConnection(boost::shared_ptr<rstudio::core::database::IConnection>* pConnection, const std::string& message);

core::Error selectState(const std::string& username,
                        IndexedDbMap pDbMap,
                        boost::shared_ptr<rstudio::core::database::IConnection> pConnection);

core::Error insertOrUpdateState(const std::string& username,
                                const std::string& dbName,
                                const std::string& dbContents,
                                boost::shared_ptr<rstudio::core::database::IConnection> pConnection);

core::Error selectSessionFolder(const std::string& sessionId,
                                std::string* pFolderUri,
                                boost::shared_ptr<rstudio::core::database::IConnection> pConnection);

void cleanupStateForUser(const std::string& username,
                         boost::shared_ptr<rstudio::core::database::IConnection> pConnection);

core::Error insertOrUpdateSessionFolder(const std::string& sessionId,
                                        const std::string& folderUri,
                                        boost::shared_ptr<rstudio::core::database::IConnection> pConnection);

core::Error deleteSessionState(const std::string& sessionId,
                               boost::shared_ptr<rstudio::core::database::IConnection> pConnection);
                               
} // namespace vscode
} // namespace server
} // namespace rstudio

#endif
