/*
 * ScimClient.hpp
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

#ifndef SCIM_CLIENT_HPP
#define SCIM_CLIENT_HPP

#include <functional>
#include <memory>

#include <boost/optional.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/Result.hpp>
#include <core/json/JsonRpc.hpp>

#include <shared_core/Error.hpp>

#include "ScimUser.hpp"


namespace rstudio {
namespace server {
namespace user_service {

using SendRequestFunction = std::function<core::Error(core::http::Request&, core::http::Response*)>;

static constexpr const char* kUserExtSchema =
    "urn:rstudio:params:scim:schemas:extension:"
    "workbench:1.0:User";

struct AttributeOptions
{
   std::string emailAttribute;
   std::string nameAttribute;
   std::string posixIdAttribute;
   std::string posixNameAttribute;
   std::string homeDirectoryAttribute;
   std::string groupsAttribute;
};

/**
 * @brief The ScimGroup struct represents a SCIM group resource.
 */
struct ScimGroup
{
   std::string id;              // The unique identifier for the group
   std::string displayName;     // The human-readable name of the group
   std::vector<std::string> members;  // The members (usernames) in the group
};

enum class AuthProtocol
{
   OpenId,
   Saml
};

/**
 * @brief Converts an AuthProtocol enum value to its string representation.
 * 
 * @param protocol The AuthProtocol enum value to convert.
 * @return A string representation of the AuthProtocol.
 */
inline std::string toString(AuthProtocol protocol)
{
   switch (protocol)
   {
      case AuthProtocol::OpenId:
         return "OpenId";
      case AuthProtocol::Saml:
         return "Saml";
      default:
         return "Unknown";
   }
}

/**
 * @brief The ScimClient class represents a client for interacting with a SCIM
 * (System for Cross-domain Identity Management) server.
 *
 * This class provides methods for locking/unlocking users, updating last
 * sign-in time, ensuring user existence, and other SCIM-related operations.
 */
class ScimClient
{
 public:
   /**
    * @brief Constructs a ScimClient object with the specified sendRequest
    * function.
    *
    * @param sendRequest The function used to send requests to the SCIM server.
    */
   ScimClient(SendRequestFunction sendRequest,
              AttributeOptions openIdOptions = {},
              AttributeOptions samlOptions = {});

   /**
    * @brief Default destructor for the ScimClient class.
    */
   ~ScimClient() = default;

   /**
    * @brief Locks the user with the specified username.
    *
    * @param posixName The posix username of the user to be locked.
    * @return An instance of the core::Error class representing any error that
    * occurred during the operation.
    */
   core::Error lockUser(const std::string& posixName) const;

   /**
    * @brief Unlocks the user with the specified username.
    *
    * @param posixName The posix username of the user to be unlocked.
    * @return An instance of the core::Error class representing any error that
    * occurred during the operation, or Success if the operation was successful.
    */
   core::Error unlockUser(const std::string& posixName) const;

   /**
    * @brief Sets the admin status for the user with the specified username.
    * 
    * @param posixName The posix username of the user to set the admin status
    * for.
    * 
    * @param isAdmin The new admin status for the user.
    * @return An instance of the core::Error class representing any error that
    * occurred during the operation, or Success if the operation was successful.
    */
   core::Error setAdmin(const std::string& posixName, bool isAdmin) const;

   /**
    * @brief Updates the last sign-in time for the user with the specified posix
    * username.
    *
    * @param posixName The username of the user to update the last sign-in time
    * for.
    * @param signInTime The new last sign-in time.
    * @return An instance of the core::Error class representing any error that
    * occurred during the operation.
    */
   core::Error
   updateLastSignIn(const std::string& posixName,
                    const boost::posix_time::ptime& signInTime) const;


   /**
   * @brief Deletes the user with the specified posix username.
   *
   * @param posixName The posix username of the user to be deleted.
   * @return An instance of the core::Error class representing any error that
   * occurred during the operation.
   */
   core::Error 
   deleteUser(const std::string& posixName) const;

   /**
    * @brief Ensures that a user with the specified username exists.
    *
    * If a user with the specified username does not exist, it will be
    * provisioned.
    *
    * @param userName The username of the user to ensure existence for. Note
    * that this is the user's IdP username, not the posix username.
    * @param groups The groups the user belongs to.
    * @return An instance of the core::Result class containing the ScimUser
    * object representing the user, or an error if the operation failed.
    */
   core::Result<ScimUser> ensureUser(const std::string& userName,
                                     const std::vector<std::string>& groups = {}) const;

   /**
    * @brief Ensures that a user with the specified username and attributes
    * exists and is up-to-date.
    * 
    * If a user with the specified username does not exist, it will be
    * provisioned. If the user exists but has different attributes, the user's
    * attributes will be update via a SCIM patch operation.
    * 
    * @param userName The username of the user to ensure existence for. Note
    * that this is the user's IdP username, not the posix username.
    * @param attributes The attributes received from the Auth provider.
    * @param authProtocol The AuthProtocol used to authenticate the user (OpenId
    * or Saml).
    * @return An instance of the core::Result class containing the ScimUser
    * object representing the user, or an error if the operation failed.
    */
   core::Result<ScimUser> ensureUser(const std::string& userName,
                                     core::json::Object& attributes,
                                     AuthProtocol authProtocol) const;



 private:
   /**
    * @brief Encodes the filter string for SCIM queries.
    *
    * @param filterString The filter string to be encoded.
    */
   void encodeFilter(std::string& filterString) const;

   /**
    * @brief Provisions a new user on the SCIM server.
    *
    * @param user The ScimUser object representing the user to be provisioned.
    * @return An instance of the core::Result class containing the ScimUser
    * object representing the provisioned user, or an error if the operation
    * failed.
    */
   core::Result<ScimUser> provisionUser(const ScimUser& user) const;

   /**
    * @brief Retrieves the user with the specified IdP username from the SCIM
    * server.
    *
    * @param userName The username of the user to retrieve.
    * @return An instance of the core::Result class containing the
    * boost::optional<ScimUser> object representing the retrieved user, or an
    * error if the operation failed.
    */
   core::Result<boost::optional<ScimUser>>
   getUser(const std::string& userName) const;

   /**
    * @brief Parses the user JSON object received from the SCIM server.
    *
    * @param userJson The core::json::Object representing the user JSON object.
    * @return An instance of the core::Result class containing the ScimUser
    * object representing the parsed user, or an error if the operation failed.
    */
   core::Result<ScimUser> parseUser(core::json::Object& userJson) const;

   /**
    * @brief Retrieves the user ID for the user with the specified posix name.
    *
    * @param posixName The posix username of the user to retrieve the ID for.
    * @param userId The output parameter to store the retrieved user ID.
    * @return An instance of the core::Error class representing any error that
    * occurred during the operation.
    */
   core::Error getUserId(const std::string& posixName,
                         std::string& userId) const;

   /**
    * @brief Applies a patch to the user with the specified ID on the SCIM
    * server.
    *
    * @param userId The ID of the user to apply the patch to.
    * @param patch The patch to be applied.
    * @return An instance of the core::Error class representing any error that
    * occurred during the operation.
    */
   core::Error patchUser(const std::string& userId,
                         const std::string& patch) const;
   /**
    * @brief Adapts the user with the specified username using the attributes
    * received from an Auth Provider.
    *
    * @param userName The username of the user to adapt.
    * @param attributes The attributes received from the Auth provider.
    * @param options The AuthOptions object that maps the attributes of the Auth
    * provider to Scim User attributes.
    * @param user The ScimUser object representing the user to adapt.
    */
   void adaptUserFromAttributes(const std::string& userName,
                  core::json::Object& attributes,
                  const AttributeOptions& options,
                  ScimUser& user) const;

   /**
    * @brief Finds a group by its display name.
    *
    * @param groupName The display name of the group to find.
    * @return An instance of the core::Result class containing an optional ScimGroup.
    *         If the group is found, the optional contains the group, otherwise it's empty.
    */
   core::Result<boost::optional<ScimGroup>> findGroupByName(const std::string& groupName) const;

   /**
    * @brief Creates a new group with the specified name and optional initial members.
    *
    * @param groupName The display name for the new group.
    * @param member The user ID of the member to add to the group.
    * @return An instance of the core::Result class containing the created ScimGroup,
    *         or an error if the operation failed.
    */
   core::Result<ScimGroup> createGroup(const std::string& groupName,
                                       const std::string& member) const;

   /**
    * @brief Adds a member to an existing group.
    *
    * @param groupId The ID of the group to modify.
    * @param member The username of the member to add.
    * @return An instance of the core::Error class representing any error that
    *         occurred during the operation.
    */
   core::Error addMemberToGroup(const std::string& groupId, const std::string& member) const;
   
   /**
    * @brief Ensures that a group with the specified name exists and has the specified member.
    *
    * @param groupName The name of the group to ensure.
    * @param member The member to add to the group.
    */
   core::Error ensureGroupWithMember(const std::string& groupName, const std::string& member) const;

   SendRequestFunction sendRequest_;
   AttributeOptions openIdOptions_;
   AttributeOptions samlOptions_;
};

} // namespace user_service
} // namespace server
} // namespace rstudio

#endif
