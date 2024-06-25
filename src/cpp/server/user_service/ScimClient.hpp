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

#include <boost/optional.hpp>

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/Result.hpp>

#include <shared_core/Error.hpp>

namespace rstudio {
namespace server {
namespace user_service {

using SendRequestFunction = std::function<core::Error(const core::http::Request&, core::http::Response*)>;

static constexpr const char* kUserExtSchema =
    "urn:rstudio:params:scim:schemas:extension:"
    "workbench:1.0:User";

struct ScimUser
{
   std::string id{""};
   std::string version{""};
   std::string userName{""};
   std::string email{""};
   std::string givenName{""};
   std::string familyName{""};
   std::string displayName{""};
   bool active{false};
   bool admin{false};
   long int userId{0};
   std::string posixName{""};
   std::string password{""};
   std::string homeDirectory{""};
   bool locked{false};
   std::string lastSignIn{""};
   std::string created{""};
   std::string lastModified{""};

   bool operator==(const ScimUser& other) const
   {
      return id == other.id &&
             version == other.version &&
             userName == other.userName &&
             email == other.email &&
             givenName == other.givenName &&
             familyName == other.familyName &&
             displayName == other.displayName &&
             active == other.active &&
             admin == other.admin &&
             userId == other.userId &&
             posixName == other.posixName &&
             password == other.password &&
             homeDirectory == other.homeDirectory &&
             locked == other.locked;
   }
};
/**
 * @brief The ScimClient class represents a client for interacting with a SCIM (System for Cross-domain Identity Management) server.
 * 
 * This class provides methods for locking/unlocking users, updating last sign-in time, ensuring user existence, and other SCIM-related operations.
 */
class ScimClient {
 public:
    /**
      * @brief Constructs a ScimClient object with the specified sendRequest function.
      * 
      * @param sendRequest The function used to send requests to the SCIM server.
      */
    ScimClient(SendRequestFunction sendRequest);

    /**
      * @brief Default destructor for the ScimClient class.
      */
    ~ScimClient() = default;

    /**
      * @brief Locks the user with the specified username.
      * 
      * @param posixName The posix username of the user to be locked.
      * @return An instance of the core::Error class representing any error that occurred during the operation.
      */
    core::Error lockUser(const std::string& posixName) const;

    /**
      * @brief Unlocks the user with the specified username.
      * 
      * @param posixName The posix username of the user to be unlocked.
      * @return An instance of the core::Error class representing any error that occurred during the operation.
      */
    core::Error unlockUser(const std::string& posixName) const;

    /**
      * @brief Updates the last sign-in time for the user with the specified posix username.
      * 
      * @param posixName The username of the user to update the last sign-in time for.
      * @param signInTime The new last sign-in time.
      * @return An instance of the core::Error class representing any error that occurred during the operation.
      */
    core::Error updateLastSignIn(const std::string& posixName, const boost::posix_time::ptime& signInTime) const;

    /**
      * @brief Ensures that a user with the specified username exists.
      * 
      * If a user with the specified username does not exist, it will be provisioned.
      * 
      * @param userName The username of the user to ensure existence for. Note that this is the user's IdP username, not the posix username.
      * @return An instance of the core::Result class containing the ScimUser object representing the user, or an error if the operation failed.
      */
    core::Result<ScimUser> ensureUser(const std::string& userName) const;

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
      * @return An instance of the core::Result class containing the ScimUser object representing the provisioned user, or an error if the operation failed.
      */
    core::Result<ScimUser> provisionUser(const ScimUser& user) const;

    /**
      * @brief Retrieves the user with the specified IdP username from the SCIM server.
      * 
      * @param userName The username of the user to retrieve.
      * @return An instance of the core::Result class containing the boost::optional<ScimUser> object representing the retrieved user, or an error if the operation failed.
      */
    core::Result<boost::optional<ScimUser>> getUser(const std::string& userName) const;

    /**
      * @brief Parses the user JSON object received from the SCIM server.
      * 
      * @param userJson The core::json::Object representing the user JSON object.
      * @return An instance of the core::Result class containing the ScimUser object representing the parsed user, or an error if the operation failed.
      */
    core::Result<ScimUser> parseUser(core::json::Object& userJson) const;

    /**
      * @brief Retrieves the user ID for the user with the specified posix name.
      * 
      * @param posixName The posix username of the user to retrieve the ID for.
      * @param userId The output parameter to store the retrieved user ID.
      * @return An instance of the core::Error class representing any error that occurred during the operation.
      */
    core::Error getUserId(const std::string& posixName, std::string& userId) const;

    /**
      * @brief Applies a patch to the user with the specified ID on the SCIM server.
      * 
      * @param userId The ID of the user to apply the patch to.
      * @param patch The patch to be applied.
      * @return An instance of the core::Error class representing any error that occurred during the operation.
      */
    core::Error patchUser(const std::string& userId, const std::string& patch) const;

    SendRequestFunction sendRequest_;
};

} // namespace user_service
} // namespace server
} // namespace rstudio

#endif
