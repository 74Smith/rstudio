/*
 * TokenFileReader.cpp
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

#include <tests/TestThat.hpp>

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
}

test_context("Token File Reader Tests")
{
   test_that("Read token string from valid token file path")
   {
      std::string tokenFileContents = "test_token";
      core::FilePath tokenFilePath = getTempTokenFile(tokenFileContents);
      auto tokenResult = readTokenFile(tokenFilePath.getAbsolutePath());
      expect_true(tokenResult);
      expect_equal(tokenResult.value(), tokenFileContents);

      // clean up
      tokenFilePath.remove();
   }

   test_that(
       "Read token string from invalid token file path (file doesn't exist)")
   {
      std::string tokenFile = "/invalid/path/to/token";
      auto tokenResult = readTokenFile(tokenFile);
      expect_false(tokenResult);
      expect_true(tokenResult.error()
                      .getProperty("description")
                      .find("token file does not exist") != std::string::npos);
   }

   test_that("Write a token string to a file")
   {
      std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
      Scope scope = {Permission::WRITE, AccessLevel::USER};
      core::FilePath tokenFilePath;
      core::FilePath::tempFilePath(tokenFilePath);
      core::Error error =
          writeNewTokenFile(tokenFilePath.getAbsolutePath(), token, scope);
      expect_false(error);
      FileMode fileMode;
      tokenFilePath.getFileMode(fileMode);
      expect_true(fileMode == core::FileMode::USER_READ_WRITE_ALL_READ);
      auto tokenResult = readTokenFile(tokenFilePath.getAbsolutePath());
      expect_true(tokenResult);
      expect_equal(tokenResult.value(), token);
   }

   test_that("Write an admin token string to a file")
   {
      std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
      Scope scope = {Permission::WRITE, AccessLevel::ADMIN};
      core::FilePath tokenFilePath;
      core::FilePath::tempFilePath(tokenFilePath);
      core::Error error =
          writeNewTokenFile(tokenFilePath.getAbsolutePath(), token, scope);
      expect_false(error);
      FileMode fileMode;
      tokenFilePath.getFileMode(fileMode);
      expect_true(fileMode == core::FileMode::USER_READ_WRITE);
      auto tokenResult = readTokenFile(tokenFilePath.getAbsolutePath());
      expect_true(tokenResult);
      expect_equal(tokenResult.value(), token);
   }

   test_that("Write token string to existing file returns error")
   {
      std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
      Scope scope = {Permission::WRITE, AccessLevel::USER};
      core::FilePath tokenFilePath = getTempTokenFile(token);
      core::Error error =
          writeNewTokenFile(tokenFilePath.getAbsolutePath(), token, scope);
      expect_true(error);
      expect_true(error.getProperty("description")
                      .find("token file already exists at provided path") !=
                  std::string::npos);
   }

   test_that("Write token string to an existing directory returns error")
   {
      std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
      Scope scope = {Permission::WRITE, AccessLevel::USER};
      core::FilePath tokenFilePath;
      core::FilePath::tempFilePath(tokenFilePath);
      tokenFilePath.ensureDirectory();
      expect_true(tokenFilePath.isDirectory());
      core::Error error =
          writeNewTokenFile(tokenFilePath.getAbsolutePath(), token, scope);
      expect_true(error);
      expect_true(
          error.getProperty("description").find("token file is a directory") !=
          std::string::npos);
   }

   test_that("Write token string with force can overwrite file")
   {
      std::string originalToken = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
      core::FilePath tokenFilePath = getTempTokenFile(originalToken);
      std::string newToken = "NEW_t0k33n!#$%&'*+-/==?^_`{|}~@.";
      Scope scope = {Permission::WRITE, AccessLevel::USER};
      core::Error error = writeNewTokenFile(
          tokenFilePath.getAbsolutePath(), newToken, scope, true);
      expect_false(error);
      auto tokenResult = readTokenFile(tokenFilePath.getAbsolutePath());
      expect_true(tokenResult);
      expect_equal(tokenResult.value(), newToken);
   }

   test_that("Validate valid token string")
   {
      std::string token = "VALID_t0k33n!#$%&'*+-/==?^_`{|}~@.";
      core::Error error = validateTokenString(token);
      expect_false(error);
   }

   test_that("Validate valid token string containing leading and trailing whitespace characters")
   {
      std::string token = " \t\r whitespace_token \n\v\f";
      core::Error error = validateTokenString(token);
      expect_false(error);       
   }

   test_that("Validate invalid token string (empty)")
   {
      std::string token = "";
      core::Error error = validateTokenString(token);
      expect_true(error);
      expect_true(error.getProperty("description").find("cannot be empty") != std::string::npos);
   }

   test_that("Validate invalid token string (only whitespace)")
   {
      std::string token = "\t  \n\v\f\r";
      core::Error error = validateTokenString(token);
      expect_true(error);
      expect_true(error.getProperty("description").find("cannot be empty") != std::string::npos);
   }

   test_that("Validate invalid token string (contains invalid characters)")
   {
      std::string token = "my-invalid-\xC7-token";
      core::Error error = validateTokenString(token);
      expect_true(error);
      expect_true(error.getProperty("description").find("contains invalid characters") != std::string::npos);
   }

   test_that("Validate invalid token string (contains whitespace characters)")
   {
      std::string token = "my-in     \nvalid-to\rken";
      core::Error error = validateTokenString(token);
      expect_true(error);
      expect_true(error.getProperty("description").find("contains invalid characters") != std::string::npos);
   }

   test_that("Add valid token from valid token file")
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

      expect_false(error);
      expect_true(tokenStore.getTokens().find(tokenString) != tokenStore.getTokens().end());

      // Get the token from the token store
      Token token = tokenStore.getTokens().at(tokenString);
      expect_true(token.isEphemeral);
      expect_false(token.isHashed);
      expect_true(token.expiry == boost::posix_time::not_a_date_time);
      expect_true(token.key == tokenString);
      expect_true(token.identity == tokenString.substr(0, 4));
      expect_true(token.name == tokenName);
      expect_true(token.scope.permission == Permission::WRITE);
      expect_true(token.scope.accessLevel == AccessLevel::USER);
      expect_true(token.filePath == tokenFilePath.getAbsolutePath());

      // clean up
      tokenFilePath.remove();
   }

   test_that("Add valid token with leading and trailing whitespace from valid token file")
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

      expect_false(error);
      expect_true(tokenStore.getTokens().find(trimmedTokenString) != tokenStore.getTokens().end());

      // Get the token from the token store
      Token token = tokenStore.getTokens().at(trimmedTokenString);
      expect_true(token.isEphemeral);
      expect_false(token.isHashed);
      expect_true(token.expiry == boost::posix_time::not_a_date_time);
      expect_true(token.key == trimmedTokenString);
      expect_true(token.identity == trimmedTokenString.substr(0, 4));
      expect_true(token.name == tokenName);
      expect_true(token.scope.permission == Permission::WRITE);
      expect_true(token.scope.accessLevel == AccessLevel::USER);

      // clean up
      tokenFilePath.remove();
   }

   test_that("Invalid token does not get added")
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

      expect_true(error);
      expect_true(tokenStore.getTokens().empty());

      // clean up
      tokenFilePath.remove();
   }
}

} // namespace api
} // namespace auth
} // namespace server
} // namespace rstudio

