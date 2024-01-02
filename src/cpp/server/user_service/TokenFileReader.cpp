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

#include <boost/regex.hpp>

#include <core/system/Environment.hpp>
#include <core/FileSerializer.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace user_service {

Error readTokenFile(const std::string tokenPath, std::string* pToken)
{
   FilePath tokenFilePath(tokenPath);
   if (!tokenFilePath.exists())
   {
      return systemError(
         boost::system::errc::no_such_file_or_directory,
         "User provisioning auth token file does not exist at provided path: " + tokenPath,
         ERROR_LOCATION);
   }

   if (tokenFilePath.isDirectory())
   {
      return systemError(
         boost::system::errc::is_a_directory,
         "User provisioning auth token file is a directory: " + tokenPath,
         ERROR_LOCATION);
   }

   Error error = readStringFromFile(tokenFilePath, pToken);
   if (error)
   {
      return systemError(
         boost::system::errc::io_error,
         "Error reading user provisioning auth token from token file: " + tokenPath,
         ERROR_LOCATION);
   }

   return Success();
}

Error validateTokenString(std::string plainTextToken)
{
   // Strip any leading or trailing whitespace
   std::string trimmedToken = boost::trim_copy(plainTextToken);
   
   if (trimmedToken.empty())
   {
      return systemError(
         boost::system::errc::not_supported,
         "User provisioning auth token file cannot be empty",
         ERROR_LOCATION);
   }

   // Check for invalid characters
   boost::regex validCharactersRegex("^[A-Za-z0-9!#$%&'*+-/==?^_`{|}~@.]+$");
   if (!boost::regex_match(trimmedToken, validCharactersRegex))
   {
      return systemError(
         boost::system::errc::not_supported,
         "User provisioning token contains invalid characters",
         ERROR_LOCATION);		
   }

   return Success();
}

Error addEphemeralToken(std::string plainTextToken,
                        std::string name,
                        std::string filePath,
                        Scope scope,
                        IAuthTokenStore& tokenStore)
{
   // Strip any leading or trailing whitespace before adding
   std::string trimmedToken = boost::trim_copy(plainTextToken);

   bool added = tokenStore.addValidToken(trimmedToken,
                                         name,
                                         scope,
                                         boost::posix_time::not_a_date_time,
                                         false,
                                         true,
                                         filePath);

   if (!added)
   {
      return systemError(
         boost::system::errc::not_supported,
         "Error while adding user provisioning token to token store",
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
   std::string token = "";
   Error error = readTokenFile(tokenPath, &token);
   if (error)
      return error;

   // Validate token
   error = validateTokenString(token);
   if (error)
   {
      error.addProperty("filePath", tokenPath);
      return error;
   }

   // Add the token to the token store
   error = addEphemeralToken(token, name, tokenPath, scope, tokenStore);
   if (error) {
      error.addProperty("filePath", tokenPath);
      return error;
   }

   return Success();
}

} // namespace user_service
} // namespace server
} // namespace rstudio
