/*
 * ServerSessionProjectStorageTests.cpp
 *
 * Copyright (C) 2026 by Posit Software, PBC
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

#include <server/session/ServerSessionProjectStorage.hpp>
#include <server/DBSessionStoragePolicy.hpp>

#include <core/Database.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/json/JsonBuilder.hpp>
#include <core/system/System.hpp>

#include <server_core/ServerDatabase.hpp>

#include <boost/filesystem.hpp>

#include "../ServerDatabaseTests.hpp"

using namespace rstudio::core;
using namespace rstudio::server;
using namespace rstudio::server::storage;
using namespace rstudio::server::session::project_storage;

using rstudio::core::json::JSON;

namespace {

static boost::shared_ptr<database::IConnection> s_testConnection = nullptr;

boost::shared_ptr<database::IConnection> initializeTestDatabase()
{
   if (s_testConnection != nullptr)
      return s_testConnection;  // Already initialized

   const char* dbProvider = std::getenv("RSTUDIO_TEST_DATABASE_PROVIDER");
   if (dbProvider != nullptr && std::string(dbProvider) == std::string("postgresql"))
   {
      auto connectionResult = test::initializePostgresqlDatabase();
      s_testConnection = connectionResult ? connectionResult.value() : nullptr;
   }
   else
   {
      static boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
      static FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string())
         .completeChildPath("project-storage-test.sqlite");
      auto connectionResult = test::initializeSQLiteDatabase(dbPath);
      s_testConnection = connectionResult ? connectionResult.value() : nullptr;
   }

   return s_testConnection;
}

void cleanupTestDatabase()
{
   if (s_testConnection)
   {
      auto error = s_testConnection->executeStr("BEGIN TRANSACTION");
      if (!error)
         error = s_testConnection->executeStr("DELETE FROM user_projects");
      if (!error)
         error = s_testConnection->executeStr("DELETE FROM project_metadata");
      if (!error)
         error = s_testConnection->executeStr("DELETE FROM licensed_users");
      if (!error)
         error = s_testConnection->executeStr("COMMIT");
   }
}

} // anonymous namespace

class ServerSessionProjectStorageTest : public ::testing::Test
{
protected:
   system::User testUser;
   std::string testUsername;
   std::string homeDir;
   int testUserId;

   void SetUp() override
   {
      Error error = system::User::getCurrentUser(testUser);
      ASSERT_FALSE(error) << "Failed to get current user: " << error.asString();
      testUsername = testUser.getUsername();
      homeDir = testUser.getHomePath().getAbsolutePath();
      testUserId = 1;

      // Initialize database connection ONCE (first call creates, subsequent calls return existing)
      auto connection = initializeTestDatabase();
      ASSERT_TRUE(connection) << "Failed to initialize test database";

      // Set the connection factory to return our static connection
      // Use a lambda that captures nothing and returns the static connection
      rstudio::server_core::database::test::setConnectionFactory([]() {
         return s_testConnection;
      });

      // Clean existing data
      cleanupTestDatabase();

      // Insert test user
      std::string insertUserSql =
         "INSERT INTO licensed_users (id, user_name, user_id, locked, last_sign_in, is_admin, posix_name) "
         "VALUES (" + std::to_string(testUserId) + ", '" + testUsername + "', " + std::to_string(testUser.getUserId()) + ", 0, '', 0, '" + testUsername + "')";
      error = connection->executeStr(insertUserSql);
      ASSERT_FALSE(error) << "Failed to insert test user: " << error.asString();
   }

   void TearDown() override
   {
      // Clean up test data (but don't destroy the connection)
     cleanupTestDatabase();

     // Clear the test database factory
     rstudio::server_core::database::test::clearConnectionFactory();

     s_testConnection.reset();
   }
};

TEST_F(ServerSessionProjectStorageTest, UpdateProject_UpdatesFields)
{
   // GIVEN: A project exists in the database
   ProjectMetadata initialProject;
   initialProject.projectId = "test-proj-001";
   initialProject.name = "Initial Project Name";
   initialProject.canonicalPath = homeDir + "/initial-project";
   initialProject.displayPath = "~/initial-project";
   initialProject.displayName = "Initial Display Name";
   initialProject.lastEditor = "RStudio";
   initialProject.editors.push_back(json::Value("RStudio"));
   initialProject.launchParams = json::Object();
   initialProject.lastRVersion = "4.3.0";
   initialProject.lastPythonVersion = "";
   initialProject.projectPaths = json::Array();
   initialProject.created = boost::posix_time::second_clock::universal_time();
   initialProject.lastUsed = boost::posix_time::second_clock::universal_time();
   initialProject.ownerId = testUserId;
   initialProject.lastSessionId = "1234587654321";

   Error insertError = upsertProjectMetadata(initialProject, testUsername);
   ASSERT_FALSE(insertError) << "Failed to insert initial project: " << insertError.asString();

   // WHEN: Update RPC is called to change the name
   http::Request request;
   json::Object rpcBody = JSON {
      { "method", "project_metadata" },
      { "kwparams", JSON {
         { "project_id", "test-proj-001" },
         { "fields", JSON {
            { "name", "Updated Project Name" },
            { "last_used", "2026-01-01T00:00:00.000Z" },
         } },
      } },
   };
   request.setBody(rpcBody.write());

   http::Response response;
   handleProjectMetadataRpc(testUsername, request, &response);

   // THEN: Response indicates success
   json::JsonRpcResponse jsonRpcResponse;
   bool parseResult = json::JsonRpcResponse::parse(response.body(), &jsonRpcResponse);
   ASSERT_TRUE(parseResult) << "Failed to parse RPC response";
   ASSERT_FALSE(jsonRpcResponse.error().isObject()) << "RPC returned error: "
      << jsonRpcResponse.error().write();

   // AND: RPC response contains expected values
   json::Object rpcResult = jsonRpcResponse.result().getObject();
   ASSERT_EQ(rpcResult["ok"].getBool(), true);

   // AND: Database reflects the updated values
   std::vector<ProjectMetadata> projects;
   Error getError = getProjectMetadata(testUsername, &projects);
   ASSERT_FALSE(getError) << "Failed to get project metadata: " << getError.asString();
   ASSERT_EQ(projects.size(), 1);

   // AND: Database values match RPC response and expected values
   ProjectMetadata dbProject = projects[0];

   ASSERT_EQ(dbProject.projectId, "test-proj-001");
   ASSERT_EQ(dbProject.name, "Updated Project Name");
   ASSERT_EQ(dbProject.canonicalPath, homeDir + "/initial-project");
   ASSERT_EQ(dbProject.displayPath, "~/initial-project");
   ASSERT_EQ(dbProject.displayName, "Initial Display Name");
   ASSERT_EQ(dbProject.lastEditor, "RStudio");
   ASSERT_EQ(dbProject.editors.getSize(), 1);
   ASSERT_EQ(dbProject.lastRVersion, "4.3.0");
   ASSERT_EQ(dbProject.lastPythonVersion, "");
   ASSERT_EQ(dbProject.ownerId, testUserId);
   ASSERT_EQ(dbProject.lastUsed, boost::posix_time::from_time_t(1767225600));
}

TEST_F(ServerSessionProjectStorageTest, NewProject_CreatesProjectInDatabase)
{
   // GIVEN: Required parameters for creating a new project
   http::Request request;
   json::Object rpcBody = JSON {
      { "method", "project_metadata" },
      { "kwparams", JSON {
         { "project_id", "1234512345678" },
         { "fields", JSON {
            { "path", homeDir + "/new-project" },
            { "name", "New Test Project" },
            { "launch_parameters", json::Object() },
            { "displayName", "New Test Display Name" },
            { "r_version", "4.4.0" },
            { "python_version", "3.11" },
            { "editor", "VSCode" },
            { "last_session_id", "1234587654321" },
         } },
      } },
   };
   request.setBody(rpcBody.write());

   // WHEN: New project RPC is called
   http::Response response;
   handleProjectMetadataRpc(testUsername, request, &response);

   // THEN: Response indicates success
   json::JsonRpcResponse jsonRpcResponse;
   bool parseResult = json::JsonRpcResponse::parse(response.body(), &jsonRpcResponse);
   ASSERT_TRUE(parseResult) << "Failed to parse RPC response";
   ASSERT_FALSE(jsonRpcResponse.error().isObject()) << "RPC returned error: "
      << jsonRpcResponse.error().write();
   json::Object rpcResult = jsonRpcResponse.result().getObject();
   ASSERT_EQ(rpcResult["ok"].getBool(), true);

   // AND: Project exists in database with expected values
   std::vector<ProjectMetadata> projects;
   Error getError = getProjectMetadata(testUsername, &projects);
   ASSERT_FALSE(getError) << "Failed to get project metadata: " << getError.asString();
   ASSERT_EQ(projects.size(), 1);

   const ProjectMetadata& dbProject = projects[0];

   // ASSERT_EQ(dbProject.projectId, projectId);
   ASSERT_EQ(dbProject.name, "New Test Project");
   ASSERT_EQ(dbProject.canonicalPath, homeDir + "/new-project");
   ASSERT_EQ(dbProject.displayPath, "~/new-project");
   ASSERT_EQ(dbProject.displayName, "New Test Display Name");
   ASSERT_EQ(dbProject.lastEditor, "VSCode");
   ASSERT_EQ(dbProject.editors.getSize(), 1);
   ASSERT_EQ(dbProject.editors[0].getString(), "VSCode");
   ASSERT_EQ(dbProject.lastRVersion, "4.4.0");
   ASSERT_EQ(dbProject.lastPythonVersion, "3.11");
   ASSERT_EQ(dbProject.ownerId, testUserId);
   ASSERT_TRUE(dbProject.launchParams.isObject());
}

TEST_F(ServerSessionProjectStorageTest, NewProject_WithMinimalFields)
{
   // GIVEN: Only required parameters for creating a new project
   http::Request request;
   json::Object rpcBody = JSON {
      { "method", "project_metadata" },
      { "kwparams", JSON {
         { "project_id", "1234512345678" },
         { "fields", JSON {
            { "path", homeDir + "/minimal-project" },
            { "name", "Minimal Project" },
            { "launch_parameters", json::Object() },
            { "last_session_id", "1234587654321" },
         } },
      } },
   };
   request.setBody(rpcBody.write());

   // WHEN: New project RPC is called
   http::Response response;
   handleProjectMetadataRpc(testUsername, request, &response);

   // THEN: Response indicates success
   json::JsonRpcResponse jsonRpcResponse;
   bool parseResult = json::JsonRpcResponse::parse(response.body(), &jsonRpcResponse);
   ASSERT_TRUE(parseResult) << "Failed to parse RPC response";
   ASSERT_FALSE(jsonRpcResponse.error().isObject()) << "RPC returned error: "
      << jsonRpcResponse.error().write();
   json::Object rpcResult = jsonRpcResponse.result().getObject();
   ASSERT_EQ(rpcResult["ok"].getBool(), true);

   // AND: Project exists in database with defaults applied
   std::vector<ProjectMetadata> projects;
   Error getError = getProjectMetadata(testUsername, &projects);
   ASSERT_FALSE(getError) << "Failed to get project metadata: " << getError.asString();
   ASSERT_EQ(projects.size(), 1);

   const ProjectMetadata& dbProject = projects[0];

   ASSERT_EQ(dbProject.projectId, "1234512345678");
   ASSERT_EQ(dbProject.name, "Minimal Project");
   ASSERT_EQ(dbProject.displayName, "Minimal Project");
   ASSERT_EQ(dbProject.lastEditor, "RStudio");
   ASSERT_EQ(dbProject.editors.getSize(), 1);
   ASSERT_EQ(dbProject.editors[0].getString(), "RStudio");
   ASSERT_EQ(dbProject.lastRVersion, "");
   ASSERT_EQ(dbProject.lastPythonVersion, "");
}

TEST_F(ServerSessionProjectStorageTest, UpdateProject_SequentialMultiFieldUpdates)
{
   // GIVEN: A project exists in the database
   ProjectMetadata initialProject;
   initialProject.projectId = "test-proj-sequential";
   initialProject.name = "Initial Name";
   initialProject.canonicalPath = homeDir + "/sequential-project";
   initialProject.displayPath = "~/sequential-project";
   initialProject.displayName = "Initial Display";
   initialProject.lastEditor = "RStudio";
   initialProject.editors.push_back(json::Value("RStudio"));
   initialProject.launchParams = json::Object();
   initialProject.lastRVersion = "4.0.0";
   initialProject.lastPythonVersion = "3.8";
   initialProject.projectPaths = json::Array();
   initialProject.created = boost::posix_time::second_clock::universal_time();
   initialProject.lastUsed = boost::posix_time::second_clock::universal_time();
   initialProject.ownerId = testUserId;
   initialProject.lastSessionId = "1234587654321";

   Error insertError = upsertProjectMetadata(initialProject, testUsername);
   ASSERT_FALSE(insertError) << "Failed to insert initial project: " << insertError.asString();

   // WHEN: First update changes half the fields (name, displayName, r_version)
   http::Request request1;
   json::Object rpcBody1 = JSON {
      { "method", "project_metadata" },
      { "kwparams", JSON {
         { "project_id", "test-proj-sequential" },
         { "fields", JSON {
            { "name", "Updated Name" },
            { "displayName", "Updated Display" },
            { "r_version", "4.5.0" },
         } },
      } },
   };
   request1.setBody(rpcBody1.write());

   http::Response response1;
   handleProjectMetadataRpc(testUsername, request1, &response1);

   json::JsonRpcResponse jsonRpcResponse1;
   bool parseResult1 = json::JsonRpcResponse::parse(response1.body(), &jsonRpcResponse1);
   ASSERT_TRUE(parseResult1);
   ASSERT_FALSE(jsonRpcResponse1.error().isObject()) << "First update returned error: "
      << jsonRpcResponse1.error().write();

   // THEN: First update fields changed, others remain unchanged
   std::vector<ProjectMetadata> projects1;
   Error getError1 = getProjectMetadata(testUsername, &projects1);
   ASSERT_FALSE(getError1);
   ASSERT_EQ(projects1.size(), 1);

   const ProjectMetadata& afterFirst = projects1[0];
   ASSERT_EQ(afterFirst.name, "Updated Name");
   ASSERT_EQ(afterFirst.displayName, "Updated Display");
   ASSERT_EQ(afterFirst.lastRVersion, "4.5.0");
   ASSERT_EQ(afterFirst.lastPythonVersion, "3.8");
   ASSERT_EQ(afterFirst.lastEditor, "RStudio");

   // WHEN: Second update changes the other half (python_version, editor, path)
   http::Request request2;
   json::Object rpcBody2 = JSON {
      { "method", "project_metadata" },
      { "kwparams", JSON {
         { "project_id", "test-proj-sequential" },
         { "fields", JSON {
            { "path", homeDir + "/sequential-project-moved" },
            { "editor", "VSCode" },
            { "python_version", "3.12" },
         } },
      } },
   };
   request2.setBody(rpcBody2.write());

   http::Response response2;
   handleProjectMetadataRpc(testUsername, request2, &response2);

   json::JsonRpcResponse jsonRpcResponse2;
   bool parseResult2 = json::JsonRpcResponse::parse(response2.body(), &jsonRpcResponse2);
   ASSERT_TRUE(parseResult2);
   ASSERT_FALSE(jsonRpcResponse2.error().isObject()) << "Second update returned error: "
      << jsonRpcResponse2.error().write();

   // THEN: Second update fields changed, first update fields preserved
   std::vector<ProjectMetadata> projects2;
   Error getError2 = getProjectMetadata(testUsername, &projects2);
   ASSERT_FALSE(getError2);
   ASSERT_EQ(projects2.size(), 1);

   const ProjectMetadata& afterSecond = projects2[0];
   ASSERT_EQ(afterSecond.name, "Updated Name");
   ASSERT_EQ(afterSecond.displayName, "Updated Display");
   ASSERT_EQ(afterSecond.lastRVersion, "4.5.0");
   ASSERT_EQ(afterSecond.lastPythonVersion, "3.12");
   ASSERT_EQ(afterSecond.lastEditor, "VSCode");
   ASSERT_EQ(afterSecond.displayPath, "~/sequential-project-moved");
   ASSERT_EQ(afterSecond.canonicalPath, homeDir + "/sequential-project-moved");
}

TEST_F(ServerSessionProjectStorageTest, UpdateProject_FailsWhenUserNotOwner)
{
   // GIVEN: A project owned by the test user
   ProjectMetadata project;
   project.projectId = "test-proj-auth";
   project.name = "Auth Test Project";
   project.canonicalPath = homeDir + "/auth-project";
   project.displayPath = "~/auth-project";
   project.displayName = "Auth Test";
   project.lastEditor = "RStudio";
   project.editors.push_back(json::Value("RStudio"));
   project.launchParams = json::Object();
   project.lastRVersion = "4.3.0";
   project.lastPythonVersion = "";
   project.projectPaths = json::Array();
   project.created = boost::posix_time::second_clock::universal_time();
   project.lastUsed = boost::posix_time::second_clock::universal_time();
   project.ownerId = testUserId;
   project.lastSessionId = "1234587654321";

   Error insertError = upsertProjectMetadata(project, testUsername);
   ASSERT_FALSE(insertError) << "Failed to insert project: " << insertError.asString();

   // AND: A second user exists
   auto connection = rstudio::server_core::database::getConnection();
   ASSERT_TRUE(connection) << "Failed to get database connection for inserting other user";
   std::string otherUsername = "otheruser";
   std::string insertOtherUserSql =
      "INSERT INTO licensed_users (id, user_name, user_id, locked, last_sign_in, is_admin, posix_name) "
      "VALUES (2, '" + otherUsername + "', 503, 0, '', 0, '" + otherUsername + "')";
   Error userError = connection->executeStr(insertOtherUserSql);
   ASSERT_FALSE(userError) << "Failed to insert other user: " << userError.asString();

   userError = connection->executeStr("UPDATE project_metadata SET owner_id = 2");
   ASSERT_FALSE(userError) << "Failed to change project owner: " << userError.asString();

   userError = connection->executeStr("UPDATE user_projects SET user_id = 2");
   ASSERT_FALSE(userError) << "Failed to change user project: " << userError.asString();

   // WHEN: The other user attempts to update the project
   http::Request request;
   json::Object rpcBody = JSON {
      { "method", "project_metadata" },
      { "kwparams", JSON {
         { "project_id", "test-proj-auth" },
         { "fields", JSON {
            { "name", "Hacked Name" },
         } },
      } },
   };
   request.setBody(rpcBody.write());

   http::Response response;
   handleProjectMetadataRpc(otherUsername, request, &response);

   // THEN: Request success, but no changes were made
   json::JsonRpcResponse jsonRpcResponse;
   ASSERT_FALSE(jsonRpcResponse.error().isObject());

   // AND: Project remains unchanged
   ProjectMetadata after;
   Error getError = getProjectMetadataById("test-proj-auth", &project);
   ASSERT_FALSE(getError) << getError.asString();
   ASSERT_EQ(project.name, "Auth Test Project");
}
