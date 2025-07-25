/*
 * ScimClientAuthTests.cpp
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
#include <tests/TestThat.hpp>

#include "ScimClientTestFixture.hpp"

namespace rstudio {
namespace server {
namespace user_service {

class ScimClientAuthTestFixture : public ScimClientTestFixture 
{
protected:
   ScimClientAuthTestFixture()
   {
      // Override the base constructor by initializing client with default attribute options
      AttributeOptions oidcOptions = {.emailAttribute = "email", .nameAttribute = "displayName"};
      client = std::make_unique<ScimClient>(
         [this](const http::Request& req, http::Response* resp) { 
            return requestSequence.sendRequest(req, resp); 
         },
         oidcOptions);
   }

   MockTransaction* expectOidcUserCreation(const std::string& email)
   {
      auto* tx = new MockTransaction();
      http::Request req;
      expectedPostUserRequest(req, email);
      req.setBody(getOidcUserRequestBody(email));
      http::Response resp;
      resp.setBody(responseBodyOidcUserCreated);
      resp.setStatusCode(http::status::Created);
      tx->when(req).thenReturn(resp);
      requestSequence.expect(tx);
      return tx;
   }

   json::Object createBasicClaims(const std::string& email)
   {
      json::Object claims;
      claims["email"] = email;
      claims["userName"] = email;
      claims["givenName"] = "Test";
      claims["familyName"] = "User";
      claims["displayName"] = "Test User";
      return claims;
   }
   
   json::Object createExtendedClaims(const std::string& email)
   {
      json::Object claims = createBasicClaims(email);
      claims["posixUserId"] = "1001";
      claims["posixUserName"] = "testuser";
      claims["homeDirectory"] = "/home/testuser";
      return claims;
   }
   
   json::Object createClaimsWithGroups(const std::string& email)
   {
      json::Object claims = createBasicClaims(email);
      claims["groups"] = json::Array();
      claims["groups"].getArray().push_back("group1");
      claims["groups"].getArray().push_back("group2");
      return claims;
   }
   
   void verifyOidcUser(const ScimUser& user)
   {
      REQUIRE(user.id == "2");
      REQUIRE(user.version == "cea2c5deff652a90");
      REQUIRE(user.userName == "test.user@test.com");
      REQUIRE(user.email == "test.user@test.com");
      // not supported yet
      REQUIRE(user.givenName == "");
      // not supported yet
      REQUIRE(user.familyName == "");
      REQUIRE(user.displayName == "Test User");
      REQUIRE(user.active == true);
      REQUIRE(user.admin == false);
      REQUIRE(user.userId == 1001);
      REQUIRE(user.posixName == "testuser");
      REQUIRE(user.password == "");
      REQUIRE(user.homeDirectory == "/home/testuser");
      REQUIRE(user.locked == false);
      REQUIRE(user.lastSignIn == "");
      REQUIRE(user.created == "2024-06-25T13:11:15");
      REQUIRE(user.lastModified == "2024-06-25T13:11:15");
   }
   
   void setupOpenIdOptions(const AttributeOptions& options = AttributeOptions())
   {
      AttributeOptions defaultOptions = {.emailAttribute = "email", .nameAttribute = "displayName"};
      AttributeOptions finalOptions = options.emailAttribute.empty() ? defaultOptions : options;
      
      client = std::make_unique<ScimClient>(
         [this](const http::Request& req, http::Response* resp) { 
            return requestSequence.sendRequest(req, resp); 
         },
         finalOptions);
   }
   
   void setupSamlOptions(const AttributeOptions& options = AttributeOptions())
   {
      AttributeOptions defaultOptions = {.emailAttribute = "email", .nameAttribute = "displayName"};
      AttributeOptions finalOptions = options.emailAttribute.empty() ? defaultOptions : options;
      AttributeOptions emptyOptions;
      
      client = std::make_unique<ScimClient>(
         [this](const http::Request& req, http::Response* resp) { 
            return requestSequence.sendRequest(req, resp); 
         },
         emptyOptions, finalOptions);
   }
};

TEST_CASE_METHOD(ScimClientAuthTestFixture, "ScimClient Auth Tests", "[scim][auth]")
{
   SECTION("OpenID Authentication")
   {
      SECTION("Can provision user from OpenID claims")
      {
         json::Object claims = createBasicClaims("test.user@test.com");

         expectUserEmailLookup("test.user@test.com", emptyResponseBody);
         expectOidcUserCreation("test.user@test.com");

         const auto result = client->ensureUser("test.user@test.com", claims, AuthProtocol::OpenId);
         REQUIRE(result);
         
         verifyOidcUser(result.value());
      }
      
      SECTION("Can provision user with additional extension attributes")
      {
         json::Object claims = createExtendedClaims("test.user@test.com");

         expectUserEmailLookup("test.user@test.com", emptyResponseBody);
         
         auto* tx = new MockTransaction();
         http::Request req;
         expectedPostUserRequest(req, "test.user@test.com");
         req.setBody(getOidcUserWithExtensionRequestBody("test.user@test.com"));
         http::Response resp;
         resp.setBody(responseBodyOidcUserCreated);
         resp.setStatusCode(http::status::Created);
         tx->when(req).thenReturn(resp);
         requestSequence.expect(tx);
         
         // Setup client with extended attribute options
         AttributeOptions options;
         options.emailAttribute = "email";
         options.nameAttribute = "displayName";
         options.posixIdAttribute = "posixUserId";
         options.posixNameAttribute = "posixUserName";
         options.homeDirectoryAttribute = "homeDirectory";
         setupOpenIdOptions(options);

         const auto result = client->ensureUser("test.user@test.com", claims, AuthProtocol::OpenId);
         REQUIRE(result);
      }
      
      SECTION("Can return existing user from OpenID claims")
      {
         json::Object claims = createBasicClaims("test.user@test.com");

         expectUserEmailLookup("test.user@test.com", responseBodyOidcUserExists);

         const auto result = client->ensureUser("test.user@test.com", claims, AuthProtocol::OpenId);
         REQUIRE(result);
         
         verifyOidcUser(result.value());
      }
      
      SECTION("Returns an error if the GET request fails")
      {
         json::Object claims = createBasicClaims("test.user@test.com");

         expectUserEmailLookup("test.user@test.com", "", http::status::InternalServerError);

         const auto result = client->ensureUser("test.user@test.com", claims, AuthProtocol::OpenId);
         REQUIRE_FALSE(result);
         
         expectErrorCode(result.error(), errc::UserServiceError);
      }
      
      SECTION("Sends PATCH request if user exists but has changed")
      {
         json::Object claims;
         claims["email"] = "newemail@test.com";
         claims["userName"] = "test.user@test.com";
         claims["displayName"] = "New Name";
         claims["posixUserId"] = "2000";
         claims["posixUserName"] = "newuser";
         claims["homeDirectory"] = "/home/newuser";

         expectUserEmailLookup("test.user@test.com", responseBodyOidcUserExists);
         
         auto* patchTx = new MockTransaction();
         http::Request req;
         expectedPatchUserRequest(req);
         req.setBody(R"(
{
   "schemas": ["urn:ietf:params:scim:api:messages:2.0:PatchOp"],
   "Operations": [
      {
         "op": "replace",
         "value": 
         {
            "displayName": "New Name",
            "urn:rstudio:params:scim:schemas:extension:workbench:1.0:User": {
               "posixUserId": 2000,
               "posixUserName": "newuser",
               "homeDirectory": "/home/newuser"
            }
         }
      },
      {
         "op": "replace",
         "path": "emails",
         "value": [
            {
               "type": "work",
               "primary": true,
               "value": "newemail@test.com"
            }
         ]
      }
   ]
})");
         http::Response resp;
         resp.setStatusCode(http::status::Ok);
         patchTx->when(req).thenReturn(resp);
         requestSequence.expect(patchTx);

         // Setup client with extended attribute options
         AttributeOptions options;
         options.emailAttribute = "email";
         options.nameAttribute = "displayName";
         options.posixIdAttribute = "posixUserId";
         options.posixNameAttribute = "posixUserName";
         options.homeDirectoryAttribute = "homeDirectory";
         setupOpenIdOptions(options);

         const auto result = client->ensureUser("test.user@test.com", claims, AuthProtocol::OpenId);
         REQUIRE(result);
      }
   }
   
   SECTION("SAML Authentication")
   {
      SECTION("Can provision user from SAML attributes")
      {
         json::Object attributes;
         attributes["email"] = "test.user@test.com";
         attributes["userName"] = "test.user@test.com";
         attributes["givenName"] = "Test";
         attributes["familyName"] = "User";
         attributes["displayName"] = "Test User";

         expectUserEmailLookup("test.user@test.com", emptyResponseBody);
         expectOidcUserCreation("test.user@test.com");

         AttributeOptions samlOptions;
         samlOptions.emailAttribute = "email";
         samlOptions.nameAttribute = "displayName";
         setupSamlOptions(samlOptions);
         
         const auto result = client->ensureUser("test.user@test.com", attributes, AuthProtocol::Saml);
         REQUIRE(result);
         
         verifyOidcUser(result.value());
      }
   }
   
   SECTION("Group Management with Auth")
   {
      SECTION("Can extract groups from OpenID claims and add user to groups")
      {
         json::Object claims = createClaimsWithGroups("test.user@test.com");

         expectUserEmailLookup("test.user@test.com", emptyResponseBody);
         
         auto* postUserTx = new MockTransaction();
         http::Request postUserReq;
         expectedPostUserRequest(postUserReq, "test.user@test.com");
         postUserReq.setBody(getOidcUserRequestBody("test.user@test.com"));
         http::Response postUserResp;
         postUserResp.setBody(responseBodyOidcUserCreated);
         postUserResp.setStatusCode(http::status::Created);
         postUserTx->when(postUserReq).thenReturn(postUserResp);
         requestSequence.expect(postUserTx);
         
         // Group 1 handling
         expectGroupLookup("group1", emptyGroupResponseBody);
         
         auto* createGroup1Tx = new MockTransaction();
         http::Request createGroup1Req;
         expectedCreateGroupRequest(createGroup1Req, "group1", "testuser");
         http::Response createGroup1Resp;
         createGroup1Resp.setBody(groupCreatedResponseBody);
         createGroup1Resp.setStatusCode(http::status::Created);
         createGroup1Tx->when(createGroup1Req).thenReturn(createGroup1Resp);
         requestSequence.expect(createGroup1Tx);
         
         // Group 2 handling
         expectGroupLookup("group2", emptyGroupResponseBody);
         
         auto* createGroup2Tx = new MockTransaction();
         http::Request createGroup2Req;
         expectedCreateGroupRequest(createGroup2Req, "group2", "testuser");
         http::Response createGroup2Resp;
         createGroup2Resp.setBody(groupCreatedResponseBody);
         createGroup2Resp.setStatusCode(http::status::Created);
         createGroup2Tx->when(createGroup2Req).thenReturn(createGroup2Resp);
         requestSequence.expect(createGroup2Tx);

         AttributeOptions options;
         options.emailAttribute = "email";
         options.nameAttribute = "displayName"; 
         options.groupsAttribute = "groups";
         setupOpenIdOptions(options);

         const auto result = client->ensureUser("test.user@test.com", claims, AuthProtocol::OpenId);
         REQUIRE(result);
      }

      SECTION("Can extract comma-separated groups from OpenID claims")
      {
         json::Object claims = createBasicClaims("test.user@test.com");
         claims["groups"] = "group1,group2,group3";

         expectUserEmailLookup("test.user@test.com", emptyResponseBody);
         
         auto* postUserTx = new MockTransaction();
         http::Request postUserReq;
         expectedPostUserRequest(postUserReq, "test.user@test.com");
         postUserReq.setBody(getOidcUserRequestBody("test.user@test.com"));
         http::Response postUserResp;
         postUserResp.setBody(responseBodyOidcUserCreated);
         postUserResp.setStatusCode(http::status::Created);
         postUserTx->when(postUserReq).thenReturn(postUserResp);
         requestSequence.expect(postUserTx);
         
         // Group 1 handling
         expectGroupLookup("group1", emptyGroupResponseBody);
         
         auto* createGroup1Tx = new MockTransaction();
         http::Request createGroup1Req;
         expectedCreateGroupRequest(createGroup1Req, "group1", "testuser");
         http::Response createGroup1Resp;
         createGroup1Resp.setBody(groupCreatedResponseBody);
         createGroup1Resp.setStatusCode(http::status::Created);
         createGroup1Tx->when(createGroup1Req).thenReturn(createGroup1Resp);
         requestSequence.expect(createGroup1Tx);
         
         // Group 2 handling
         expectGroupLookup("group2", emptyGroupResponseBody);
         
         auto* createGroup2Tx = new MockTransaction();
         http::Request createGroup2Req;
         expectedCreateGroupRequest(createGroup2Req, "group2", "testuser");
         http::Response createGroup2Resp;
         createGroup2Resp.setBody(groupCreatedResponseBody);
         createGroup2Resp.setStatusCode(http::status::Created);
         createGroup2Tx->when(createGroup2Req).thenReturn(createGroup2Resp);
         requestSequence.expect(createGroup2Tx);
         
         // Group 3 handling
         expectGroupLookup("group3", emptyGroupResponseBody);
         
         auto* createGroup3Tx = new MockTransaction();
         http::Request createGroup3Req;
         expectedCreateGroupRequest(createGroup3Req, "group3", "testuser");
         http::Response createGroup3Resp;
         createGroup3Resp.setBody(groupCreatedResponseBody);
         createGroup3Resp.setStatusCode(http::status::Created);
         createGroup3Tx->when(createGroup3Req).thenReturn(createGroup3Resp);
         requestSequence.expect(createGroup3Tx);

         AttributeOptions options;
         options.emailAttribute = "email";
         options.nameAttribute = "displayName"; 
         options.groupsAttribute = "groups";
         setupOpenIdOptions(options);

         const auto result = client->ensureUser("test.user@test.com", claims, AuthProtocol::OpenId);
         REQUIRE(result);
      }
   }
}

} // namespace user_service
} // namespace server
} // namespace rstudio
