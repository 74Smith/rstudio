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

#include <tests/TestThat.hpp>
#include <shared_core/Error.hpp>
#include <core/json/JsonRpc.hpp>

#include "AppRolesRpc.hpp"

#include "../test_mocks/MockAsyncConnection.hpp"

using namespace rstudio::core;
using namespace rstudio::server::test_mocks;

namespace rstudio {
namespace server {
namespace external_apps {

namespace {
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

template <typename T>
void validateResponse(
    boost::shared_ptr<MockAsyncConnection> connection,
    json::JsonRpcResponse& expectedResponse,
    const std::string& expectedField = "",
    std::function<void(const T&, const T&)> validateResult = nullptr)
{
   expect_true(connection->writeReponseCalled);
   json::JsonRpcResponse jsonRpcResponse;
   const auto success = json::JsonRpcResponse::parse(
       connection->response().body(), &jsonRpcResponse);
   expect_true(success);

   if (expectedResponse.error().isObject())
   {
      LOG_DEBUG_MESSAGE("Expected error: " +
                        expectedResponse.error().getObject().write());
      LOG_DEBUG_MESSAGE("Actual error: " +
                        jsonRpcResponse.error().getObject().write());
      expect_true(jsonRpcResponse.error().isObject());
      expect_true(jsonRpcResponse.error().getObject()["code"] ==
                  expectedResponse.error().getObject()["code"]);
   }
   else
   {
      expect_true(jsonRpcResponse.result().isBool());
      expect_true(jsonRpcResponse.result().getBool() ==
                  expectedResponse.result().getBool());

      if (!expectedField.empty())
      {
         T expectedValue;
         T actualValue;
         expect_true(jsonRpcResponse.hasField(expectedField));
         jsonRpcResponse.getField(expectedField, &actualValue);
         expectedResponse.getField(expectedField, &expectedValue);
         validateResult(expectedValue, actualValue);
      }
   }
}
} // anonymous namespace

test_context("External App Roles RPC tests")
{
   test_that("getRolesHandler returns all roles")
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

      expect_true(connection->writeReponseCalled);
      expect_true(store.getRolesUsername == "user1");
      expect_true(store.getRolesAppName.empty());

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
          { expect_true(expectedRoles.write() == actualRoles.write()); });
   }

   test_that("getRolesHandler returns an error if the store returns an error")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(storeError);

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("getRolesHandler returns an empty list if the user has no roles")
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

      expect_true(connection->writeReponseCalled);
      expect_true(store.getRolesUsername == "user1");

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setResult(true);
      expectedResponse.setField("roles", json::Array());

      validateResponse<json::Array>(
          connection,
          expectedResponse,
          "roles",
          [](const json::Array& expectedRoles, const json::Array& actualRoles)
          { expect_true(expectedRoles.write() == actualRoles.write()); });
   }

   test_that("getRolesHandler returns roles for a specific app")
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

      expect_true(connection->writeReponseCalled);
      expect_true(store.getRolesUsername == "user1");
      expect_true(store.getRolesAppName == "app1");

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
          { expect_true(expectedRoles.write() == actualRoles.write()); });
   }

   test_that("getRolesHander using username param")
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

      expect_true(connection->writeReponseCalled);
      expect_true(store.getRolesUsername == "user1");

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
          { expect_true(expectedRoles.write() == actualRoles.write()); });
   }

   test_that("getRolesHandler returns error if the RPC is root and username "
             "was not provided")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, "Missing username parameter for get_roles request.", ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("getRolesHandler returns error if the RPC is not root and a "
             "different username was provided")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::Unauthorized, "Unauthorized to access roles for other users.", ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("setInstanceRolesHandler sets the roles for a user")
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

      setInstanceRolesHandler("user1", connection, store);

      expect_true(connection->writeReponseCalled);
      expect_true(store.setRolesUsername == "user1");

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setResult(true);

      validateResponse<json::Object>(connection, expectedResponse);
      expect_true(store.setRolesRoles.size() == 2);
      expect_true(store.setRolesRoles[0] == "role2");
      expect_true(store.setRolesRoles[1] == "role3");
      expect_true(store.setRolesAppName == "app1");
      expect_true(store.setRolesInstanceId == "instance1");
   }

   test_that(
       "setInstanceRolesHandler returns an error if the store returns an error")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(storeError);

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("setInstanceRolesHandler returns an error if the request is "
             "missing the app name")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("setInstanceRolesHandler returns an error if the request is "
             "missing the instance_id")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("setInstanceRolesHandler returns an error if the request is "
             "missing the roles list")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("setInstanceRolesHandler using username param")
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

      expect_true(connection->writeReponseCalled);
      expect_true(store.setRolesUsername == "user1");

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setResult(true);

      validateResponse<json::Object>(connection, expectedResponse);
      expect_true(store.setRolesRoles.size() == 2);
      expect_true(store.setRolesRoles[0] == "role2");
      expect_true(store.setRolesRoles[1] == "role3");
      expect_true(store.setRolesAppName == "app1");
      expect_true(store.setRolesInstanceId == "instance1");
   }

   test_that("setInstanceRolesHandler returns error if the RPC is root and "
             "username was not provided")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("setInstanceRolesHandler returns error if the RPC is not root and "
             "a different username was provided")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::Unauthorized, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("addRoleHandler adds a role to a user")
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

      expect_true(connection->writeReponseCalled);
      expect_true(store.addRoleUsername == "user1");

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setResult(true);

      validateResponse<json::Object>(connection, expectedResponse);
      expect_true(store.addRoleRole == Role("app1", "role2", "instance1", true));
   }

   test_that("addRoleHandler returns an error if the store returns an error")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(storeError);

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that(
       "addRoleHandler returns an error if the request is missing the app name")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("addRoleHandler returns an error if the request is missing the "
             "role name")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("addRoleHandler returns an error if the request is missing the "
             "instance_id")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("addRoleHandler with username param")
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

      expect_true(connection->writeReponseCalled);
      expect_true(store.addRoleUsername == "user1");

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setResult(true);

      validateResponse<json::Object>(connection, expectedResponse);
      expect_true(store.addRoleRole == Role("app1", "role2", "instance1", true));
   }

   test_that("addRoleHandler returns error if the RPC is root and username was "
             "not provided")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("addRoleHandler returns error if the RPC is not root and a "
             "different username was provided")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::Unauthorized, ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("removeRoleHandler removes a role from a user")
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

      expect_true(connection->writeReponseCalled);
      expect_true(store.removeRoleUsername == "user1");

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setResult(true);

      validateResponse<json::Object>(connection, expectedResponse);
      expect_true(store.removeRoleRole == Role("app1", "role1", "instance1"));
   }

   test_that("removeRoleHandler returns an error if the store returns an error")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(storeError);

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("removeRoleHandler returns an error if the request is missing the "
             "app name")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, "Missing role_name parameter for remove_role request.", ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("removeRoleHandler returns an error if the request is missing the "
             "role name")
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
      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, "Missing role_name parameter for remove_role request.", ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("removeRoleHandler returns an error if the request is missing the "
             "instance_id")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, "Missing instance_id parameter for remove_role request.", ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("removeRoleHandler using username param")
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

      expect_true(connection->writeReponseCalled);
      expect_true(store.removeRoleUsername == "user1");

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setResult(true);

      validateResponse<json::Object>(connection, expectedResponse);
      expect_true(store.removeRoleRole == Role("app1", "role1", "instance1"));
   }

   test_that("removeRoleHandler returns error if the RPC is root and username "
             "was not provided")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::ParamMissing, "Missing username parameter for get_roles request.", ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }

   test_that("removeRoleHandler returns error if the RPC is not root and a "
             "different username was provided")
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

      expect_true(connection->writeReponseCalled);

      json::JsonRpcResponse expectedResponse;
      expectedResponse.setError(
          Error(json::errc::Unauthorized, "Unauthorized to access roles for other users.", ERROR_LOCATION));

      validateResponse<json::Object>(connection, expectedResponse);
   }
}

} // namespace external_apps
} // namespace server
} // namespace rstudio
