/*
 * TokenFileTests.cpp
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

#include <core/DateTime.hpp>
#include <core/FileSerializer.hpp>

#include <shared_core/FilePath.hpp>

#include <gtest/gtest.h>

#include <server/auth/api/TokenFile.hpp>
#include <server/auth/api/IAuthTokenStore.hpp>
#include <server/auth/api/AuthTokenStore.hpp>

using namespace rstudio::core;
using namespace boost::posix_time;

namespace rstudio {
namespace server {
namespace auth {
namespace api {

namespace {

core::FilePath getTempTokenFile(std::string contents = "")
{
   core::FilePath tokenDir;
   core::FilePath::tempFilePath(tokenDir);
   tokenDir.ensureFile();

   core::appendToFile(tokenDir, contents);

   return tokenDir;
}

class MockTokenStore : public IAuthTokenStore
{
public:
   MockTokenStore() {}

   TokenMap tokenMap_;

   virtual bool validateRequest(const core::http::Request& request,
                                const ApiTokenType apiTokeType = ApiTokenType::USER_SERVICE) override
   {
      return false;
   }

   virtual bool validateApiRequest(const core::http::Request& request,
                                   const std::string& username,
                                   const Permission perm,
                                   const AccessLevel accessLevel,
                                   bool impersonate,
                                   bool requireUser,
                                   std::string* pTokenName,
                                   std::string* pRequestName) override
   {
      return true;
   }

   virtual bool validateStoredToken(const std::string& plainTextToken, const bool checkUnhashedKeys, Token* pToken) override
   {
      return false;
   }

   virtual Result<std::string> addValidToken(const std::string& name,
                              Scope scope,
                              boost::posix_time::ptime expiry,
                              const std::string& plainTextToken = std::string(),
                              bool shouldHash = true,
                              bool isEphemeral = false,
                              const std::string& filePath = std::string(),
                              const ApiTokenType apiTokenType = ApiTokenType::USER_SERVICE,
                              const std::string& username = std::string(),
                              const std::string& tokenHash = std::string()) override
   {
      if (findTokenByKey(plainTextToken))
         return Unexpected(systemError(boost::system::errc::file_exists,
                                       "Token already exists",
                                       ERROR_LOCATION));

      if (findTokenByHash(plainTextToken))
         return Unexpected(systemError(boost::system::errc::file_exists,
                                       "Token already exists",
                                       ERROR_LOCATION));
      
      if (findTokenByName(name))
         return Unexpected(systemError(boost::system::errc::file_exists,
                                       "Token with name already exists",
                                       ERROR_LOCATION));

      const auto now = second_clock::universal_time();

      tokenMap_[plainTextToken] = {plainTextToken,
                                   plainTextToken.substr(0, 4),
                                   name,
                                   filePath,
                                   expiry,
                                   now,
                                   now,
                                   scope,
                                   shouldHash,
                                   isEphemeral};

      return plainTextToken;
   }

   virtual bool isTokenEphemeral(const std::string& name) override
   {
      return false;
   }

   virtual bool revokeToken(const std::string& name) override
   {
      return false;
   }

   virtual const TokenMap& getTokens() override
   {
      return tokenMap_;
   }

 private:
   bool findTokenByKey(const std::string& plainTextToken)
   {
      return tokenMap_.find(plainTextToken) != tokenMap_.end();
   }

   // TODO: would be nice to use two maps and tease apart the usages in the tests
   bool findTokenByHash(const std::string& plainTextToken)
   {
      return tokenMap_.find(plainTextToken) != tokenMap_.end();
   }

   bool findTokenByName(const std::string& name)
   {
      for (auto& tokenPair : tokenMap_)
      {
         if (tokenPair.second.name == name)
            return true;
      }
      return false;
   }
};

} // anonymous namespace

TEST(TokenFileTest, ReadTokenStringFromValidTokenFilePath)
{
   std::string tokenFileContents = "test_token";
   core::FilePath tokenFilePath = getTempTokenFile(tokenFileContents);
   auto tokenResult = readTokenFile(tokenFilePath.getAbsolutePath());
   EXPECT_TRUE(tokenResult);
   EXPECT_EQ(tokenResult.value(), tokenFileContents);

   // clean up
   tokenFilePath.remove();
}

TEST(TokenFileTest, ReadTokenStringFromInvalidTokenFilePath)
{
   std::string tokenFile = "/invalid/path/to/token";
   auto tokenResult = readTokenFile(tokenFile);
   EXPECT_FALSE(tokenResult);
   EXPECT_NE(tokenResult.error()
                .getProperty("description")
                .find("token file does not exist"), std::string::npos);
}

TEST(TokenFileTest, WriteTokenStringToFile)
{
   std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
   Scope scope = {Permission::WRITE, AccessLevel::USER};
   core::FilePath tokenFilePath;
   core::FilePath::tempFilePath(tokenFilePath);
   core::Error error =
       writeNewTokenFile(tokenFilePath.getAbsolutePath(), token, scope);
   EXPECT_FALSE(error);
   FileMode fileMode;
   tokenFilePath.getFileMode(fileMode);
   EXPECT_EQ(fileMode, core::FileMode::USER_READ_WRITE_ALL_READ);
   auto tokenResult = readTokenFile(tokenFilePath.getAbsolutePath());
   EXPECT_TRUE(tokenResult);
   EXPECT_EQ(tokenResult.value(), token);
}

TEST(TokenFileTest, WriteAdminTokenStringToFile)
{
   std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
   Scope scope = {Permission::WRITE, AccessLevel::ADMIN};
   core::FilePath tokenFilePath;
   core::FilePath::tempFilePath(tokenFilePath);
   core::Error error =
       writeNewTokenFile(tokenFilePath.getAbsolutePath(), token, scope);
   EXPECT_FALSE(error);
   FileMode fileMode;
   tokenFilePath.getFileMode(fileMode);
   EXPECT_EQ(fileMode, core::FileMode::USER_READ_WRITE);
   auto tokenResult = readTokenFile(tokenFilePath.getAbsolutePath());
   EXPECT_TRUE(tokenResult);
   EXPECT_EQ(tokenResult.value(), token);
}

TEST(TokenFileTest, WriteTokenStringToExistingFileReturnsError)
{
   std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
   Scope scope = {Permission::WRITE, AccessLevel::USER};
   core::FilePath tokenFilePath = getTempTokenFile(token);
   core::Error error =
       writeNewTokenFile(tokenFilePath.getAbsolutePath(), token, scope);
   EXPECT_TRUE(error);
   EXPECT_NE(error.getProperty("description")
                .find("token file already exists at provided path"),
              std::string::npos);
}

TEST(TokenFileTest, WriteTokenStringToExistingDirectoryReturnsError)
{
   std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
   Scope scope = {Permission::WRITE, AccessLevel::USER};
   core::FilePath tokenFilePath;
   core::FilePath::tempFilePath(tokenFilePath);
   tokenFilePath.ensureDirectory();
   EXPECT_TRUE(tokenFilePath.isDirectory());
   core::Error error =
       writeNewTokenFile(tokenFilePath.getAbsolutePath(), token, scope);
   EXPECT_TRUE(error);
   EXPECT_NE(
       error.getProperty("description").find("token file is a directory"),
       std::string::npos);
}

TEST(TokenFileTest, WriteTokenStringWithForceCanOverwriteFile)
{
   std::string originalToken = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
   core::FilePath tokenFilePath = getTempTokenFile(originalToken);
   std::string newToken = "NEW_t0k33n!#$%&'*+-/==?^_`{|}~@.";
   Scope scope = {Permission::WRITE, AccessLevel::USER};
   core::Error error = writeNewTokenFile(
       tokenFilePath.getAbsolutePath(), newToken, scope, true);
   EXPECT_FALSE(error);
   auto tokenResult = readTokenFile(tokenFilePath.getAbsolutePath());
   EXPECT_TRUE(tokenResult);
   EXPECT_EQ(tokenResult.value(), newToken);
}

TEST(TokenFileTest, ValidateValidTokenString)
{
   std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
   core::Error error = validateTokenString(token);
   EXPECT_FALSE(error);
}

TEST(TokenFileTest, ValidateValidTokenStringWithWhitespace)
{
   std::string token = " \t\r whitespace_token \n\v\f";
   core::Error error = validateTokenString(token);
   EXPECT_FALSE(error);
}

TEST(TokenFileTest, ValidateInvalidTokenStringEmpty)
{
   std::string token = "";
   core::Error error = validateTokenString(token);
   EXPECT_TRUE(error);
   EXPECT_NE(error.getProperty("description").find("cannot be empty"), std::string::npos);
}

TEST(TokenFileTest, ValidateInvalidTokenStringOnlyWhitespace)
{
   std::string token = "\t  \n\v\f\r";
   core::Error error = validateTokenString(token);
   EXPECT_TRUE(error);
   EXPECT_NE(error.getProperty("description").find("cannot be empty"), std::string::npos);
}

TEST(TokenFileTest, ValidateInvalidTokenStringInvalidChars)
{
   std::string token = "my-invalid-\xC7-token";
   core::Error error = validateTokenString(token);
   EXPECT_TRUE(error);
   EXPECT_NE(error.getProperty("description").find("contains invalid characters"), std::string::npos);
}

TEST(TokenFileTest, ValidateInvalidTokenStringWithWhitespace)
{
   std::string token = "my-in     \nvalid-to\rken";
   core::Error error = validateTokenString(token);
   EXPECT_TRUE(error);
   EXPECT_NE(error.getProperty("description").find("contains invalid characters"), std::string::npos);
}

TEST(TokenFileTest, AddValidTokenFromValidTokenFile)
{
   MockTokenStore tokenStore;
   std::string tokenName = "My Test Token";
   std::string tokenString = "my!test_t0keN";
   core::FilePath tokenFilePath = getTempTokenFile(tokenString);

   core::Error error = addToken(
      tokenFilePath.getAbsolutePath(),
      tokenName,
      {Permission::WRITE, AccessLevel::USER},
      tokenStore);

   EXPECT_FALSE(error);
   EXPECT_NE(tokenStore.getTokens().find(tokenString), tokenStore.getTokens().end());

   // Get the token from the token store
   Token token = tokenStore.getTokens().at(tokenString);
   EXPECT_TRUE(token.isEphemeral);
   EXPECT_FALSE(token.isHashed);
   EXPECT_EQ(token.expiry, boost::posix_time::not_a_date_time);
   EXPECT_EQ(token.key, tokenString);
   EXPECT_EQ(token.identity, tokenString.substr(0, 4));
   EXPECT_EQ(token.name, tokenName);
   EXPECT_EQ(token.scope.permission, Permission::WRITE);
   EXPECT_EQ(token.scope.accessLevel, AccessLevel::USER);
   EXPECT_EQ(token.filePath, tokenFilePath.getAbsolutePath());

   // clean up
   tokenFilePath.remove();
}

TEST(TokenFileTest, AddValidTokenWithWhitespaceFromValidTokenFile)
{
   MockTokenStore tokenStore;
   std::string tokenName = "My Test Token";
   std::string tokenString = "  \t  my!test_t0keN\n\r\v\f";
   std::string trimmedTokenString = "my!test_t0keN";
   core::FilePath tokenFilePath = getTempTokenFile(tokenString);

   core::Error error = addToken(
      tokenFilePath.getAbsolutePath(),
      tokenName,
      {Permission::WRITE, AccessLevel::USER},
      tokenStore);

   EXPECT_FALSE(error);
   EXPECT_NE(tokenStore.getTokens().find(trimmedTokenString), tokenStore.getTokens().end());

   // Get the token from the token store
   Token token = tokenStore.getTokens().at(trimmedTokenString);
   EXPECT_TRUE(token.isEphemeral);
   EXPECT_FALSE(token.isHashed);
   EXPECT_EQ(token.expiry, boost::posix_time::not_a_date_time);
   EXPECT_EQ(token.key, trimmedTokenString);
   EXPECT_EQ(token.identity, trimmedTokenString.substr(0, 4));
   EXPECT_EQ(token.name, tokenName);
   EXPECT_EQ(token.scope.permission, Permission::WRITE);
   EXPECT_EQ(token.scope.accessLevel, AccessLevel::USER);

   // clean up
   tokenFilePath.remove();
}

TEST(TokenFileTest, InvalidTokenDoesNotGetAdded)
{
   MockTokenStore tokenStore;
   std::string tokenName = "My Test Token";
   std::string tokenString = "my!tes    t_t0 \n keN";
   core::FilePath tokenFilePath = getTempTokenFile(tokenString);

   core::Error error = addToken(
      tokenFilePath.getAbsolutePath(),
      tokenName,
      {Permission::WRITE, AccessLevel::USER},
      tokenStore);

   EXPECT_TRUE(error);
   EXPECT_TRUE(tokenStore.getTokens().empty());

   // clean up
   tokenFilePath.remove();
}

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio