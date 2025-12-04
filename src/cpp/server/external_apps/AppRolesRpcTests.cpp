/*
 * AppRolesRpcTests.cpp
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

#include <gtest/gtest.h>
#include <shared_core/Error.hpp>
#include <core/json/JsonRpc.hpp>

#include "AppRolesRpc.hpp"

#include "../test_mocks/MockAsyncConnection.hpp"

using namespace rstudio::core;
using namespace rstudio::server::test_mocks;

namespace rstudio {
namespace server {
namespace external_apps {

// Making the mock class visible outside anonymous namespace so all tests can access it
class MockAppRolesStore : public IAppRolesStore
{
 public:
   virtual ~MockAppRolesStore() = default;

   std::map<std::string, std::vector<Role>> getRolesRoles;
   Error getRolesError{Success()};
   std::string getRolesUsername;
   std::string getRolesAppName;
   std::string getRolesInstanceId;
   virtual Result<std::vector<Role>>
   getRoles(const std::string& username,
            const std::string& appName = "",
            const std::string& instanceId = "") override
   {
      if (getRolesError)
         return Unexpected(getRolesError);

      getRolesUsername = username;
      getRolesAppName = appName;

      auto it = getRolesRoles.find(username);
      if (it == getRolesRoles.end())
         return std::vector<Role>();

      return it->second;
   }

   Error setRolesError{Success()};
   std::vector<std::string> setRolesRoles;
   std::string setRolesAppName;
   std::string setRolesInstanceId;
   std::string setRolesUsername;
   virtual Error
   setInstanceRoles(const std::string& username,
                   const std::string& appName,
                   const std::string& instanceId,
                   const std::vector<std::string>& roleNames) override
   {
      if (setRolesError)
         return setRolesError;

      setRolesRoles = roleNames;
      setRolesAppName = appName;
      setRolesInstanceId = instanceId;
      setRolesUsername = username;

      return Success();
   }

   Error addRoleError{Success()};
   Role addRoleRole;
   std::string addRoleUsername;
   virtual Error
   addRole(const std::string& username,
           const Role& role,
           core::database::DatabaseConnection dbConn = nullptr) override
   {
      if (addRoleError)
         return addRoleError;

      addRoleRole = role;
      addRoleUsername = username;

      return Success();
   }

   Error removeRoleError{Success()};
   Role removeRoleRole;
   std::string removeRoleUsername;
   virtual Error removeRole(const std::string& username,
                            const Role& role) override
   {
      if (removeRoleError)
         return removeRoleError;

      removeRoleRole = role;
      removeRoleUsername = username;

      return Success();
   }
};

namespace {

// Helper function for validation
template <typename T>
void validateResponse(
    boost::shared_ptr<MockAsyncConnection> connection,
    json::JsonRpcResponse& expectedResponse,
    const std::string& expectedField = "",
    std::function<void(const T&, const T&)> validateResult = nullptr)
{
   EXPECT_TRUE(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto success = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   EXPECT_TRUE(success);

   if (expectedResponse.error().isObject())
   {
      LOG_DEBUG_MESSAGE("Expected error: " +
                        expectedResponse.error().getObject().write());
      LOG_DEBUG_MESSAGE("Actual error: " +
                        jsonRpcResponse.error().getObject().write());
      EXPECT_TRUE(jsonRpcResponse.error().isObject());
      EXPECT_TRUE(jsonRpcResponse.error().getObject()["code"] ==
                  expectedResponse.error().getObject()["code"]);
   }
   else
   {
      EXPECT_TRUE(jsonRpcResponse.result().isBool());
      EXPECT_TRUE(jsonRpcResponse.result().getBool() ==
                  expectedResponse.result().getBool());

      if (!expectedField.empty())
      {
         T expectedValue;
         T actualValue;
         EXPECT_TRUE(jsonRpcResponse.hasField(expectedField));
         jsonRpcResponse.getField(expectedField, &actualValue);
         expectedResponse.getField(expectedField, &expectedValue);
         validateResult(expectedValue, actualValue);
      }
   }
}

} // anonymous namespace

TEST(ServerTest, AppRolesRpcGetsAllRoles)
{
   http::Request request;
   request.setBody(
       R"({
         "method": "/get_app_roles",
         "params": []
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockAppRolesStore store;
   store.getRolesRoles["user1"] = {Role("app1", "role1", "instance1"),
                                   Role("app2", "role2", "instance2")};

   getRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.getRolesUsername == "user1");
   EXPECT_TRUE(store.getRolesAppName.empty());

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);
   json::Object role1;
   role1["role_name"] = "role1";
   role1["is_default"] = false;

   json::Object role2;
   role2["role_name"] = "role2";
   role2["is_default"] = false;

   json::Array instance1Roles;
   instance1Roles.push_back(role1);

   json::Array instance2Roles;
   instance2Roles.push_back(role2);

   json::Object instance1;
   instance1["instance1"] = instance1Roles;

   json::Object instance2;
   instance2["instance2"] = instance2Roles;

   json::Object roles;
   roles["app1"] = instance1;
   roles["app2"] = instance2;

   expectedResponse.setField("roles", roles);

   validateResponse<json::Array>(
       connection,
       expectedResponse,
       "roles",
       [](const json::Array& expectedRoles, const json::Array& actualRoles)
       { EXPECT_TRUE(expectedRoles.write() == actualRoles.write()); });
}

TEST(ServerTest, AppRolesRpcReturnsErrorOnStoreError)
{
   http::Request request;
   request.setBody(
       R"({
         "method": "/get_app_roles",
         "params": []
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockAppRolesStore store;
   Error storeError = Error(json::errc::InvalidRequest, ERROR_LOCATION);
   store.getRolesError = storeError;

   getRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(storeError);

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcReturnsRolesForSpecificApp)
{
   http::Request request;
   request.setBody(
       R"({
         "method": "/get_app_roles",
         "params": [
            {
               "app_name": "app1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockAppRolesStore store;
   store.getRolesRoles["user1"] = {Role("app1", "role1", "instance1"),
                                   Role("app2", "role2", "instance2")};

   getRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.getRolesUsername == "user1");
   EXPECT_TRUE(store.getRolesAppName == "app1");

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);

   json::Object role1;
   role1["role_name"] = "role1";
   role1["is_default"] = false;

   json::Array instance1Roles;
   instance1Roles.push_back(role1);

   json::Object instance1;
   instance1["instance1"] = instance1Roles;

   json::Object roles;
   roles["app1"] = instance1;

   expectedResponse.setField("roles", roles);

   validateResponse<json::Array>(
       connection,
       expectedResponse,
       "roles",
       [](const json::Array& expectedRoles, const json::Array& actualRoles)
       { EXPECT_TRUE(expectedRoles.write() == actualRoles.write()); });
}

TEST(ServerTest, AppRolesRpcErrorWhenNonRootWithDifferentUsername)
{
   http::Request request;
   request.setBody(
       R"({
         "method": "/get_app_roles",
         "params": [
            {
               "username": "user2"
            }
         ]
      })");

   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockAppRolesStore store;
   store.getRolesRoles["user2"] = {Role("app1", "role1", "instance1"),
                                   Role("app2", "role2", "instance2")};

   getRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::Unauthorized, "Unauthorized to access roles for other users.", ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcSetsUserRoles)
{
   http::Request request;
   request.setBody(
       R"({
         "method": "/set_app_roles",
         "params": [
            {
               "app_name": "app1",
               "instance_id": "instance1",
               "roles": [
                  "role2",
                  "role3"
               ]
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   MockAppRolesStore store;

   setInstanceRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.setRolesUsername == "user1");

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);

   validateResponse<json::Object>(connection, expectedResponse);
   EXPECT_TRUE(store.setRolesRoles.size() == 2);
   EXPECT_TRUE(store.setRolesRoles[0] == "role2");
   EXPECT_TRUE(store.setRolesRoles[1] == "role3");
   EXPECT_TRUE(store.setRolesAppName == "app1");
   EXPECT_TRUE(store.setRolesInstanceId == "instance1");
}

TEST(ServerTest, AppRolesRpcReturnsEmptyListForNoRoles)
{
   http::Request request;
   request.setBody(
       R"({
         "method": "/get_app_roles",
         "params": []
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockAppRolesStore store;

   getRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.getRolesUsername == "user1");

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);
   expectedResponse.setField("roles", json::Array());

   validateResponse<json::Array>(
       connection,
       expectedResponse,
       "roles",
       [](const json::Array& expectedRoles, const json::Array& actualRoles)
       { EXPECT_TRUE(expectedRoles.write() == actualRoles.write()); });
}

TEST(ServerTest, AppRolesRpcHandlesUsernameParam)
{
   http::Request request;
   request.setBody(
       R"({
         "method": "/get_app_roles",
         "params": [
            {
               "username": "user1"
            }
         ]
      })");

   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockAppRolesStore store;
   store.getRolesRoles["user1"] = {Role("app1", "role1", "instance1"),
                                   Role("app2", "role2", "instance2")};

   getRolesHandler("root", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.getRolesUsername == "user1");

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);

   json::Object role1;
   role1["role_name"] = "role1";
   role1["is_default"] = false;

   json::Array instance1Roles;
   instance1Roles.push_back(role1);

   json::Object instance1;
   instance1["instance1"] = instance1Roles;

   json::Object roles;
   roles["app1"] = instance1;

   expectedResponse.setField("roles", roles);

   validateResponse<json::Array>(
       connection,
       expectedResponse,
       "roles",
       [](const json::Array& expectedRoles, const json::Array& actualRoles)
       { EXPECT_TRUE(expectedRoles.write() == actualRoles.write()); });
}

TEST(ServerTest, AppRolesRpcErrorWhenRootWithoutUsername)
{
   http::Request request;
   request.setBody(
       R"({
         "method": "/get_app_roles",
         "params": []
      })");

   auto connection = boost::make_shared<MockAsyncConnection>(request);
   MockAppRolesStore store;
   store.getRolesRoles["user1"] = {Role("app1", "role1", "instance1"),
                                   Role("app2", "role2", "instance2")};

   getRolesHandler("root", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, "Missing username parameter for get_roles request.", ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcSetInstanceErrorOnStoreError)
{
   MockAppRolesStore store;
   Error storeError = Error(json::errc::InvalidRequest, ERROR_LOCATION);
   store.setRolesError = storeError;

   http::Request request;
   request.setBody(
       R"({
         "method": "/set_app_roles",
         "params": [
            {
               "app_name": "app1",
               "instance_id": "instance1",
               "roles": [
                  "role2",
                  "role3"
               ]
            }
         ]

      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   setInstanceRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(storeError);

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcSetInstanceErrorMissingAppName)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/set_app_roles",
         "params": [
            {
               "instsance_id": "instance1",
               "roles": [
                  "role2",
                  "role3"
               ]
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   setInstanceRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcSetInstanceErrorMissingInstanceId)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/set_app_roles",
         "params": [
            {
               "app_name": "app1",
               "roles": [
                  "role2",
                  "role3"
               ]
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   setInstanceRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcSetInstanceErrorMissingRoles)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/set_app_roles",
         "params": [
            {
               "app_name": "app1",
               "instance_id": "instance1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   setInstanceRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcSetInstanceWithUsername)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/set_app_roles",
         "params": [
            {
               "username": "user1",
               "app_name": "app1",
               "instance_id": "instance1",
               "roles": [
                  "role2",
                  "role3"
               ]
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   setInstanceRolesHandler("root", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.setRolesUsername == "user1");

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);

   validateResponse<json::Object>(connection, expectedResponse);
   EXPECT_TRUE(store.setRolesRoles.size() == 2);
   EXPECT_TRUE(store.setRolesRoles[0] == "role2");
   EXPECT_TRUE(store.setRolesRoles[1] == "role3");
   EXPECT_TRUE(store.setRolesAppName == "app1");
   EXPECT_TRUE(store.setRolesInstanceId == "instance1");
}

TEST(ServerTest, AppRolesRpcSetInstanceErrorRootMissingUsername)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/set_app_roles",
         "params": [
            {
               "app_name": "app1",
               "instance_id": "instance1",
               "roles": [
                  "role2",
                  "role3"
               ]
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   setInstanceRolesHandler("root", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcSetInstanceErrorNonRootDifferentUser)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/set_app_roles",
         "params": [
            {
               "username": "user2",
               "app_name": "app1",
               "instance_id": "instance1",
               "roles": [
                  "role2",
                  "role3"
               ]
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   setInstanceRolesHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::Unauthorized, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcAddRoleToUser)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/add_app_role",
         "params": [
            {
               "app_name": "app1",
               "role_name": "role2",
               "instance_id": "instance1",
               "is_default": true
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   addRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.addRoleUsername == "user1");

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);

   validateResponse<json::Object>(connection, expectedResponse);
   EXPECT_TRUE(store.addRoleRole == Role("app1", "role2", "instance1", true));
}

TEST(ServerTest, AppRolesRpcAddRoleErrorOnStoreError)
{
   MockAppRolesStore store;
   Error storeError = Error(json::errc::InvalidRequest, ERROR_LOCATION);
   store.addRoleError = storeError;

   http::Request request;
   request.setBody(
       R"({
         "method": "/add_app_role",
         "params": [
            {
               "app_name": "app1",
               "role_name": "role2",
               "instance_id": "instance1",
               "is_default": true
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   addRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(storeError);

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcAddRoleErrorMissingAppName)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/add_app_role",
         "params": [
            {
               "role_name": "role2",
               "instance_id": "instance1",
               "is_default": true
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   addRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcAddRoleErrorMissingRoleName)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/add_app_role",
         "params": [
            {
               "app_name": "app1",
               "instance_id": "instance1",
               "is_default": true
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   addRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcAddRoleErrorMissingInstanceId)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/add_app_role",
         "params": [
            {
               "app_name": "app1",
               "role_name": "role2",
               "is_default": true
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   addRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcAddRoleWithUsername)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/add_app_role",
         "params": [
            {
               "username": "user1",
               "app_name": "app1",
               "role_name": "role2",
               "instance_id": "instance1",
               "is_default": true
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   addRoleHandler("root", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.addRoleUsername == "user1");

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);

   validateResponse<json::Object>(connection, expectedResponse);
   EXPECT_TRUE(store.addRoleRole == Role("app1", "role2", "instance1", true));
}

TEST(ServerTest, AppRolesRpcAddRoleErrorRootMissingUsername)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/add_app_role",
         "params": [
            {
               "app_name": "app1",
               "role_name": "role2",
               "instance_id": "instance1",
               "is_default": true
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   addRoleHandler("root", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcAddRoleErrorNonRootDifferentUser)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/add_app_role",
         "params": [
            {
               "username": "user2",
               "app_name": "app1",
               "role_name": "role2",
               "instance_id": "instance1",
               "is_default": true
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   addRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::Unauthorized, ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcRemoveRoleFromUser)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/remove_app_role",
         "params": [
            {
               "app_name": "app1",
               "role_name": "role1",
               "instance_id": "instance1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   removeRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.removeRoleUsername == "user1");

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);

   validateResponse<json::Object>(connection, expectedResponse);
   EXPECT_TRUE(store.removeRoleRole == Role("app1", "role1", "instance1"));
}

TEST(ServerTest, AppRolesRpcRemoveRoleErrorOnStoreError)
{
   MockAppRolesStore store;
   Error storeError = Error(json::errc::InvalidRequest, ERROR_LOCATION);
   store.removeRoleError = storeError;

   http::Request request;
   request.setBody(
       R"({
         "method": "/remove_app_role",
         "params": [
            {
               "app_name": "app1",
               "role_name": "role1",
               "instance_id": "instance1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   removeRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(storeError);

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcRemoveRoleErrorMissingAppName)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/remove_app_role",
         "params": [
            {
               "role_name": "role1",
               "instance_id": "instance1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   removeRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, "Missing role_name parameter for remove_role request.", ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcRemoveRoleErrorMissingRoleName)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/remove_app_role",
         "params": [
            {
               "app_name": "app1",
               "instance_id": "instance1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   removeRoleHandler("user1", connection, store);
   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, "Missing role_name parameter for remove_role request.", ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcRemoveRoleErrorMissingInstanceId)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/remove_app_role",
         "params": [
            {
               "app_name": "app1",
               "role_name": "role1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   removeRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, "Missing instance_id parameter for remove_role request.", ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcRemoveRoleWithUsername)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/remove_app_role",
         "params": [
            {
               "username": "user1",
               "app_name": "app1",
               "role_name": "role1",
               "instance_id": "instance1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   removeRoleHandler("root", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);
   EXPECT_TRUE(store.removeRoleUsername == "user1");

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setResult(true);

   validateResponse<json::Object>(connection, expectedResponse);
   EXPECT_TRUE(store.removeRoleRole == Role("app1", "role1", "instance1"));
}

TEST(ServerTest, AppRolesRpcRemoveRoleErrorRootMissingUsername)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/remove_app_role",
         "params": [
            {
               "app_name": "app1",
               "role_name": "role1",
               "instance_id": "instance1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   removeRoleHandler("root", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::ParamMissing, "Missing username parameter for get_roles request.", ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

TEST(ServerTest, AppRolesRpcRemoveRoleErrorNonRootDifferentUser)
{
   MockAppRolesStore store;

   http::Request request;
   request.setBody(
       R"({
         "method": "/remove_app_role",
         "params": [
            {
               "username": "user2",
               "app_name": "app1",
               "role_name": "role1",
               "instance_id": "instance1"
            }
         ]
      })");
   auto connection = boost::make_shared<MockAsyncConnection>(request);

   removeRoleHandler("user1", connection, store);

   EXPECT_TRUE(connection->writeReponseCalled);

   json::JsonRpcResponse expectedResponse;
   expectedResponse.setError(
       Error(json::errc::Unauthorized, "Unauthorized to access roles for other users.", ERROR_LOCATION));

   validateResponse<json::Object>(connection, expectedResponse);
}

} // namespace external_apps
} // namespace server
} // namespace rstudio