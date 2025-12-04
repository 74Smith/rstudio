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

#include <gtest/gtest.h>

#include "../ServerDatabaseTests.hpp"
#include "OAuthRedirectHandler.hpp"

using namespace rstudio::core;
using namespace rstudio::core::database;
using namespace rstudio::server::openid_auth;
using namespace rstudio::server::test;

namespace {

TEST(OAuthRedirectTest, CodesCanBeRegisteredAndQueried)
{
   FilePath dbPath;
   ASSERT_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   auto connectionResult = initializeSQLiteDatabase(dbPath);
   ASSERT_TRUE(connectionResult);
   boost::shared_ptr<IConnection> connection = connectionResult.value();
   
   const std::string state = system::generateUuid(false);
   bool exists;
   std::string code;
   ASSERT_FALSE(getOAuthCode(state, &code, &exists, connection));
   EXPECT_FALSE(exists);
   EXPECT_TRUE(code.empty());

   ASSERT_FALSE(registerOAuthCode(state, "code_value", connection));

   // Only one code can be registered at a time.
   ASSERT_FALSE(registerOAuthCode(state, "code_value2", connection));

   ASSERT_FALSE(getOAuthCode(state, &code, &exists, connection));
   EXPECT_TRUE(exists);
   EXPECT_TRUE(code == "code_value");

   // Repeat lookups fail.
   ASSERT_FALSE(getOAuthCode(state, &code, &exists, connection));
   EXPECT_FALSE(exists);
   EXPECT_TRUE(code == "code_value");

   ASSERT_FALSE(dbPath.removeIfExists());
}

TEST(OAuthRedirectTest, HandlesMalformedRequests)
{
   http::Request req;
   http::Response resp;

   handleGetOAuthAuthCode(req, &resp);
   EXPECT_TRUE(resp.statusCode() == http::status::BadRequest);

   handleOAuthRedirect(req, &resp);
   EXPECT_TRUE(resp.statusCode() == http::status::BadRequest);

   // No code or error parameter.
   http::Request req2; // Parsing query parameters cannot be undone, so we need a new one.
   req2.setUri("?state=some_state");
   handleOAuthRedirect(req2, &resp);
   EXPECT_TRUE(resp.statusCode() == http::status::BadRequest);
}

TEST(OAuthRedirectTest, HandlesAuthorizationCodesAndErrors)
{
   http::Request req;
   http::Response resp;
   FilePath dbPath;
   ASSERT_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   auto connectionResult = initializeSQLiteDatabase(dbPath);
   ASSERT_TRUE(connectionResult);
   boost::shared_ptr<IConnection> connection = connectionResult.value();

   const std::string state = system::generateUuid(false);

   req.setUri("?state=" + state);
   handleGetOAuthAuthCode(req, &resp, connection);
   EXPECT_TRUE(resp.statusCode() == http::status::NotFound);

   http::Request req2;
   req2.setUri("?code=code_value&state=" + state);
   handleOAuthRedirect(req2, &resp, connection);
   EXPECT_TRUE(resp.statusCode() == http::status::Ok);

   http::Request req3;
   req3.setUri("?state=" + state);
   handleGetOAuthAuthCode(req3, &resp, connection);
   EXPECT_TRUE(resp.statusCode() == http::status::Ok);
   EXPECT_TRUE(resp.body() == "{\"code\":\"code_value\"}");

   // Repeat lookups fail.
   handleGetOAuthAuthCode(req3, &resp, connection);
   EXPECT_TRUE(resp.statusCode() == http::status::NotFound);

   ASSERT_FALSE(dbPath.removeIfExists());
}

TEST(OAuthRedirectTest, HandlesOauthErrors)
{
   http::Request req;
   http::Response resp;
   FilePath dbPath;
   ASSERT_FALSE(FilePath::tempFilePath(".sqlite", dbPath));
   auto connectionResult = initializeSQLiteDatabase(dbPath);
   ASSERT_TRUE(connectionResult);
   boost::shared_ptr<IConnection> connection = connectionResult.value();

   const std::string state = system::generateUuid(false);

   req.setUri("?error=access_denied&state=" + state);
   handleOAuthRedirect(req, &resp, connection);
   EXPECT_TRUE(resp.statusCode() == http::status::Forbidden);
   EXPECT_TRUE(resp.body() == "Authorization failed with code 'access_denied'.");

   http::Request req2;
   req2.setUri("?state=" + state);
   handleGetOAuthAuthCode(req2, &resp, connection);
   EXPECT_TRUE(resp.statusCode() == http::status::Forbidden);

   ASSERT_FALSE(dbPath.removeIfExists());
}

} // anonymous namespace