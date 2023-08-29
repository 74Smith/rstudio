/*
 * OAuthRedirectHandlerTests.cpp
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

#include <tests/vendor/catch.hpp>

#include "../ServerDatabaseTests.hpp"
#include "OAuthRedirectHandler.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::openid_auth;
using namespace rstudio::server::test;

namespace {

void run(boost::shared_ptr<IConnection> connection)
{
   SECTION("OAuth codes can registered and queried")
   {
      const std::string state = system::generateUuid(false);
      bool exists;
      std::string code;
      REQUIRE_FALSE(getOAuthCode(state, &code, &exists, connection));
      CHECK_FALSE(exists);
      CHECK(code.empty());

      REQUIRE_FALSE(registerOAuthCode(state, "code_value", connection));

      // Only one code can be registered at a time.
      REQUIRE_FALSE(registerOAuthCode(state, "code_value2", connection));

      REQUIRE_FALSE(getOAuthCode(state, &code, &exists, connection));
      CHECK(exists);
      CHECK(code == "code_value");

      // Repeat lookups fail.
      REQUIRE_FALSE(getOAuthCode(state, &code, &exists, connection));
      CHECK_FALSE(exists);
      CHECK(code == "code_value");
   }
}

} // anonymous namespace

TEST_CASE("OAuth Codes (Sqlite)", "[database][integration][sqlite]")
{
   FilePath dbPath;
   REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);
   run(connection);

   REQUIRE_FALSE(dbPath.removeIfExists());
}

TEST_CASE("OAuth Codes (Postgres)", "[database][integration][.postgres]")
{
   boost::shared_ptr<IConnection> connection = initializePostgresqlDatabase();
   run(connection);
}

TEST_CASE("OAuth Codes (RPC Handlers)", "[rpc]")
{
   http::Request req;
   http::Response resp;

   SECTION("Empty or malformed requests generate errors")
   {
      handleGetOAuthAuthCode(req, &resp);
      CHECK(resp.statusCode() == http::status::BadRequest);

      handleOAuthRedirect(req, &resp);
      CHECK(resp.statusCode() == http::status::BadRequest);

      // No code or error parameter.
      http::Request req2; // Parsing query parameters cannot be undone, so we need a new one.
      req2.setUri("?state=some_state");
      handleOAuthRedirect(req2, &resp);
      CHECK(resp.statusCode() == http::status::BadRequest);
   }

   SECTION("OAuth authorization codes can be captured and retrieved")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      const std::string state = system::generateUuid(false);

      req.setUri("?state=" + state);
      handleGetOAuthAuthCode(req, &resp, connection);
      CHECK(resp.statusCode() == http::status::NotFound);

      http::Request req2;
      req2.setUri("?code=code_value&state=" + state);
      handleOAuthRedirect(req2, &resp, connection);
      CHECK(resp.statusCode() == http::status::Ok);

      http::Request req3;
      req3.setUri("?state=" + state);
      handleGetOAuthAuthCode(req3, &resp, connection);
      CHECK(resp.statusCode() == http::status::Ok);
      CHECK(resp.body() == "{\"code\":\"code_value\"}");

      // Repeat lookups fail.
      handleGetOAuthAuthCode(req3, &resp, connection);
      CHECK(resp.statusCode() == http::status::NotFound);

      REQUIRE_FALSE(dbPath.removeIfExists());
   }

   SECTION("OAuth errors are handled correctly")
   {
      FilePath dbPath;
      REQUIRE_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
      boost::shared_ptr<IConnection> connection = initializeSQLiteDatabase(dbPath);

      const std::string state = system::generateUuid(false);

      req.setUri("?error=access_denied&state=" + state);
      handleOAuthRedirect(req, &resp, connection);
      CHECK(resp.statusCode() == http::status::Forbidden);
      CHECK(resp.body() == "Authorization failed with code 'access_denied'.");

      http::Request req2;
      req2.setUri("?state=" + state);
      handleGetOAuthAuthCode(req2, &resp, connection);
      CHECK(resp.statusCode() == http::status::Forbidden);

      REQUIRE_FALSE(dbPath.removeIfExists());
   }
}
