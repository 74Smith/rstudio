/*
 * ServerDatabricksAuth.hpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#ifndef SERVER_DATABRICKS_AUTH_HPP
#define SERVER_DATABRICKS_AUTH_HPP

#include <core/Database.hpp>
#include <core/http/AsyncConnection.hpp>

namespace rstudio {
namespace server {
namespace databricks {

// Data structure for RPC calls.
struct DatabricksInstance {
   std::string url;
   bool authenticated;
   std::string clientId;
   std::set<std::string> scopes;

   core::json::Value toJson() const
   {
      core::json::Object out;
      out["url"] = url;
      out["authenticated"] = authenticated;
      if (!clientId.empty())
      {
         out["client_id"] = clientId;
      }
      if (!scopes.empty())
      {
         core::json::Array scopeArray;
         for (const auto& it : scopes)
         {
            scopeArray.push_back(it);
         }
         out["scopes"] = scopeArray;
      }
      return out;
   }
};

// RPC handler for querying available Databricks instances, if any, from the
// homepage.
void handleListDatabricksInstances(const std::string& username,
                                   const core::http::Request& request,
                                   core::http::Response* pResponse,
                                   boost::shared_ptr<core::database::IConnection> connection = boost::shared_ptr<core::database::IConnection>());

core::Error initialize();

} // namespace databricks
} // namespace server
} // namespace rstudio

#endif // SERVER_DATABRICKS_AUTH_HPP
