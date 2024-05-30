/*
 * AppRoles.hpp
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

#ifndef EXTERNAL_APP_ROLES
#define EXTERNAL_APP_ROLES

#include <core/Database.hpp>
#include <shared_core/Error.hpp>
#include <core/Result.hpp>

namespace rstudio {
namespace server {
namespace external_apps {

struct Role
{
   std::string appName;
   std::string roleName;
   std::string accountName;
   bool isDefault{false};
   Role() = default;
   Role(const std::string& appName,
        const std::string& roleName,
        const std::string& accountName,
        bool isDefault = false)
       : appName(appName),
         roleName(roleName),
         accountName(accountName),
         isDefault(isDefault)
   {
   }
   bool operator== (const Role& other) const
   {
      return appName == other.appName &&
             roleName == other.roleName &&
             accountName == other.accountName &&
             isDefault == other.isDefault;
   }
};

class IAppRolesStore
{
public:
   virtual ~IAppRolesStore() = default;

   /**
    * @brief Retrieves the roles assigned to a user for a given app from the
    * database.
    *
    * @param username The username of the user.
    * @param appName (Optional) The name of the app. If not provided, all roles
    * for the user will be returned.
    * @return core::Result<std::vector<std::string>> A Result object containing
    * a vector of role names or a core::Error.
    */
   virtual core::Result<std::vector<Role>> getRoles(const std::string& username,
                                                    const std::string& appName = "",
                                                    const std::string& accountName = "") = 0;

   /**
    * @brief Sets the roles assigned to a user for a given app and account in
    * the database. Any existing roles that are not in the provided list will be
    * removed. Roles set using this method will not be marked as default.
    *
    * @param username The username of the user.
    * @param appName The name of the app.
    * @param accountName The name of the account.
    * @param roles The list of role names to set.
    * @return core::Error An Error object indicating success or failure.
    */
   virtual core::Error setAccountRoles(const std::string& username,
                                       const std::string& appName,
                                       const std::string& accountName,
                                       const std::vector<std::string>& roleNames) = 0;

   /**
    * @brief Adds a role to a user for a given app in the database. If the role
    * already exists, it will be updated.
    *
    * @param username The username of the user.
    * @param role The role to add.
    * @return core::Error An Error object indicating success or failure.
    */
   virtual core::Error addRole(const std::string& username,
                               const Role& role,
                               core::database::DatabaseConnection dbConn = nullptr) = 0;

   /**
    * @brief Removes a role from a user for a given app in the database.
    *
    * @param username The username of the user.
    * @param role The role to remove.
    * @return core::Error An Error object indicating success or failure.
    */
   virtual core::Error removeRole(const std::string& username, const Role& role) = 0;
};

class AppRolesStore : public IAppRolesStore
{
 public:
   /**
    * @brief Constructor for AppRolesStore.
    *
    * @param getConnection A function that returns a database connection.
    */
   AppRolesStore(core::database::DatabaseConnectionFactory getConnection);

   virtual core::Result<std::vector<Role>>
   getRoles(const std::string& username,
            const std::string& appName = "",
            const std::string& accountName = "") override;

   virtual core::Error
   setAccountRoles(const std::string& username,
                   const std::string& appName,
                   const std::string& accountName,
                   const std::vector<std::string>& roleNames) override;

   virtual core::Error
   addRole(const std::string& username,
           const Role& role,
           core::database::DatabaseConnection dbConn = nullptr) override;

   virtual core::Error removeRole(const std::string& username,
                                  const Role& role) override;

 private:
   core::Result<int>
   getUserId(const std::string& username,
             const core::database::DatabaseConnection dbConn) const;
   core::database::DatabaseConnectionFactory getConnection_;
};

} // namespace external_apps
} // namespace server
} // namespace rstudio

#endif
