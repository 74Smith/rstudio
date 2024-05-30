/*
 * AppRoles.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

#include "AppRoles.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace external_apps {

AppRolesStore::AppRolesStore(database::DatabaseConnectionFactory getConnection)
    : getConnection_(std::move(getConnection))
{
}

Result<std::vector<Role>>
AppRolesStore::getRoles(const std::string& username,
                        const std::string& appName,
                        const std::string& instanceId)
{
   const auto dbConn = getConnection_();
   if (!dbConn)
      return Unexpected(
          systemError(boost::system::errc::resource_unavailable_try_again,
                      "Failed to get database connection",
                      ERROR_LOCATION));

   auto idResult = getUserId(username, dbConn);
   if (!idResult)
      return Unexpected(idResult.error());

   int userId = idResult.value();

   std::string queryString = "SELECT app_name, role_name, instance_identifier, is_default FROM "
                             "external_app_roles WHERE user_id = :uid";
   if (!appName.empty())
      queryString += " AND app_name = :an";
   if (!instanceId.empty())
      queryString += " AND instance_identifier = :id";

   auto query = dbConn->query(queryString).withInput(userId);

   if (!appName.empty())
      query.withInput(appName);
   if (!instanceId.empty())
      query.withInput(instanceId);

   database::Rowset rowset;
   Error error = dbConn->execute(query, rowset);
   if (error)
      return Unexpected(error);

   std::vector<Role> roles;
   for (const auto& row : rowset)
   {
      Role role(row.get<std::string>("app_name"),
                row.get<std::string>("role_name"),
                row.get<std::string>("instance_identifier"),
                row.get<int>("is_default") == 1);
      roles.push_back(role);
   }

   return roles;
}

Error AppRolesStore::setInstanceRoles(const std::string& username,
                                     const std::string& appName,
                                     const std::string& instanceId,
                                     const std::vector<std::string>& roleNames)
{
   const auto dbConn = getConnection_();
   if (!dbConn)
      return systemError(boost::system::errc::resource_unavailable_try_again,
                         "Failed to get database connection",
                         ERROR_LOCATION);

   auto idResult = getUserId(username, dbConn);
   if (!idResult)
      return idResult.error();

   int userId = idResult.value();

   database::Transaction transaction(dbConn);

   auto deleteQuery =
       dbConn
           ->query("DELETE FROM external_app_roles WHERE user_id = "
                   ":uid AND app_name = :an AND instance_identifier = :id")
           .withInput(userId)
           .withInput(appName)
           .withInput(instanceId);

   Error error = dbConn->execute(deleteQuery);
   if (error)
      return error;

   for (const auto& roleName : roleNames)
   {
      Role role(appName, roleName, instanceId, false);
      error = addRole(username, role, dbConn);
      if (error)
         return error;
   }

   transaction.commit();

   return Success();
}

Error AppRolesStore::addRole(const std::string& username,
                             const Role& role,
                             database::DatabaseConnection dbConn)
{
   if (!dbConn)
      dbConn = getConnection_();
   if (!dbConn)
      return systemError(boost::system::errc::resource_unavailable_try_again,
                         "Failed to get database connection",
                         ERROR_LOCATION);

   auto idResult = getUserId(username, dbConn);
   if (!idResult)
      return idResult.error();

   int userId = idResult.value();

   auto insertQuery =
       dbConn
           ->query("INSERT INTO external_app_roles (user_id, app_name, role_name, "
                   "instance_identifier, is_default) VALUES (:uid, :an, :rn, :acn, :def)"
                   "ON CONFLICT (user_id, app_name, role_name, instance_identifier) DO UPDATE "
                   "SET is_default = :def")
           .withInput(userId)
           .withInput(role.appName)
           .withInput(role.name)
           .withInput(role.instanceId)
           .withInput(role.isDefault ? 1 : 0);

   Error error = dbConn->execute(insertQuery);
   if (error)
      return error;

   return Success();
}

Error AppRolesStore::removeRole(const std::string& username, const Role& role)
{
   const auto dbConn = getConnection_();
   if (!dbConn)
      return systemError(boost::system::errc::resource_unavailable_try_again,
                         "Failed to get database connection",
                         ERROR_LOCATION);

   auto idResult = getUserId(username, dbConn);
   if (!idResult)
      return idResult.error();

   int userId = idResult.value();

   auto deleteQuery =
       dbConn
           ->query("DELETE FROM external_app_roles WHERE user_id = "
                   ":uid AND app_name = :an AND role_name = :rn AND "
                   "instance_identifier = :id AND is_default = :def")
           .withInput(userId)
           .withInput(role.appName)
           .withInput(role.name)
           .withInput(role.instanceId)
           .withInput(role.isDefault ? 1 : 0);

   Error error = dbConn->execute(deleteQuery);
   if (error)
      return error;

   return Success();
}

Result<int>
AppRolesStore::getUserId(const std::string& username,
                         const database::DatabaseConnection dbConn) const
{
   int userId = -1;
   auto idQuery = dbConn
                      ->query("SELECT id FROM licensed_users WHERE (user_name "
                              "= :un OR posix_name = :pn)")
                      .withInput(username)
                      .withInput(username)
                      .withOutput(userId);

   Error error = dbConn->execute(idQuery);
   if (error)
      return Unexpected(error);

   if (userId == -1)
      return Unexpected(systemError(boost::system::errc::invalid_argument,
                                    "User does not exist",
                                    ERROR_LOCATION));

   return userId;
}

} // namespace external_app_roles
} // namespace server
} // namespace rstudio
