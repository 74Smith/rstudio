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

#include "TokenFileReader.hpp"

#include "AuthTokenStore.hpp"
#include <boost/regex.hpp>

#include <core/FileSerializer.hpp>
#include <core/system/Environment.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {

Result<std::string> readTokenFile(const std::string tokenPath)
{
   std::string token;
   FilePath tokenFilePath(tokenPath);
   if (!tokenFilePath.exists())
   {
      return core::Unexpected(
          systemError(boost::system::errc::no_such_file_or_directory,
                      "User provisioning auth token file does not exist at "
                      "provided path: " +
                          tokenPath,
                      ERROR_LOCATION));
   }

   if (tokenFilePath.isDirectory())
   {
      return core::Unexpected(systemError(
          boost::system::errc::is_a_directory,
          "User provisioning auth token file is a directory: " + tokenPath,
          ERROR_LOCATION));
   }

   Error error = readStringFromFile(tokenFilePath, &token);
   if (error)
   {
      return core::Unexpected(systemError(
          boost::system::errc::io_error,
          "Error reading user provisioning auth token from token file: " +
              tokenPath,
          ERROR_LOCATION));
   }

   return token;
}

Error writeNewTokenFile(const std::string& tokenPath,
                        const std::string& token,
                        const Scope& scope,
                        bool force)
{
   FilePath tokenFilePath(tokenPath);

   if (tokenFilePath.isDirectory())
   {
      return systemError(boost::system::errc::is_a_directory,
                         "User provisioning auth token file is a directory: " +
                             tokenPath,
                         ERROR_LOCATION);
   }

   if (tokenFilePath.exists() && !force)
   {
      return systemError(boost::system::errc::file_exists,
                         "User provisioning auth token file already exists at "
                         "provided path: " +
                             tokenPath,
                         ERROR_LOCATION);
   }

   Error error = writeStringToFile(tokenFilePath, token);

   if (error)
   {
      return systemError(
          boost::system::errc::io_error,
          "Error writing user provisioning auth token to token file: " +
              tokenPath,
          ERROR_LOCATION);
   }

      // Update file permissions based on scope
   if (scope.accessLevel == AccessLevel::USER)
   {
      error = tokenFilePath.changeFileMode(core::FileMode::USER_READ_WRITE_ALL_READ);
      if (error)
      {
         tokenFilePath.remove();
         return error;
      }
   }
   else if (scope.accessLevel == AccessLevel::ADMIN)
   {
      error = tokenFilePath.changeFileMode(core::FileMode::USER_READ_WRITE);
      if (error)
      {
         tokenFilePath.remove();
         return error;
      }
   }

   return Success();
}

Error validateTokenString(std::string plainTextToken)
{
   // Strip any leading or trailing whitespace
   std::string trimmedToken = boost::trim_copy(plainTextToken);

   if (trimmedToken.empty())
   {
      return systemError(boost::system::errc::not_supported,
                         "User provisioning auth token file cannot be empty",
                         ERROR_LOCATION);
   }

   // Check for invalid characters
   boost::regex validCharactersRegex("^[A-Za-z0-9!#$%&'*+-/==?^_`{|}~@.]+$");
   if (!boost::regex_match(trimmedToken, validCharactersRegex))
   {
      return systemError(boost::system::errc::not_supported,
                         "User provisioning token contains invalid characters",
                         ERROR_LOCATION);
   }

   return Success();
}

Error addToken(std::string tokenPath,
               std::string name,
               Scope scope,
               IAuthTokenStore& tokenStore)
{
   // Validate token path
   auto tokenResult = readTokenFile(tokenPath);
   if (!tokenResult)
   {
      Error error = tokenResult.error();
      // If the token file doesn't exist, generate a new token and write it to
      // the file
      if (error.getCode() == boost::system::errc::no_such_file_or_directory)
      {
         auto newTokenResult = AuthTokenStore::generateToken();
         if (!newTokenResult)
         {
            error = newTokenResult.error();
            error.addProperty("filePath", tokenPath);
            return error;
         }
         std::string newToken = newTokenResult.value();
         error = writeNewTokenFile(tokenPath, newToken, scope);
         if (error)
         {
            error.addProperty("filePath", tokenPath);
            return error;
         }
         LOG_INFO_MESSAGE("Generated new user provisioning token and wrote it "
                          "to file: " +
                          tokenPath);
         tokenResult = newToken;
      }
      else
      {
         error.addProperty("filePath", tokenPath);
         return error;
      }
   }

   std::string token = tokenResult.value();

   // Validate token
   Error error = validateTokenString(token);
   if (error)
   {
      error.addProperty("filePath", tokenPath);
      return error;
   }

   // Strip any leading or trailing whitespace before adding
   std::string trimmedToken = boost::trim_copy(token);

   bool added = false;

   if (!added)
   {
      Error error = systemError(
          boost::system::errc::not_supported,
          "Error while adding user provisioning token to token store",
          ERROR_LOCATION);
      error.addProperty("filePath", tokenPath);
      return error;
   }

   return Success();
}

} // namespace user_service
} // namespace server
} // namespace rstudio
