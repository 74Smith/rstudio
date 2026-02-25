/*
 * OauthTestsHelpers.hpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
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
#ifndef OAUTH_TESTS_HELPERS_HPP
#define OAUTH_TESTS_HELPERS_HPP

#include <gtest/gtest.h>
#include <boost/filesystem.hpp>

#include <shared_core/FilePath.hpp>

#include "../ServerDatabaseTests.hpp"
#include "../admin_ui/ConfigTypes.gen.hpp"

using namespace rstudio::server::test;
using namespace rstudio::server::admin_ui::config::workbench::oauth_integrations;

namespace rstudio::server::oauth_integrations::tests {

inline std::pair<FilePath, boost::shared_ptr<database::IConnection>> setupTestDatabase()
{
   boost::filesystem::path tempPath = boost::filesystem::temp_directory_path();
   FilePath dbPath = FilePath(boost::filesystem::canonical(tempPath).string())
                         .completeChildPath("custom-oauth-test.sqlite");

   auto connectionResult = initializeSQLiteDatabase(dbPath);
   if (!connectionResult)
   {
      ADD_FAILURE() << "Failed to initialize database: " << connectionResult.error().asString();
      return {dbPath, nullptr};
   }
   return {dbPath, connectionResult.value()};
}

inline void cleanupTestDatabase(const FilePath& dbPath)
{
   if (boost::filesystem::exists(dbPath.getAbsolutePath()))
   {
      ASSERT_FALSE(dbPath.removeIfExists());
   }
}

// Helper function to create a test Section with all required fields
inline custom_oauth::Section createTestSection(
    const std::string& key = "test-provider",
    const std::string& name = "Test Provider",
    const std::string& clientId = "test-client-id",
    const std::string& clientSecret = "test-client-secret", // pragma: allowlist secret
    const std::string& authorizeUrl = "https://example.com/oauth/authorize",
    const std::string& tokenUrl = "https://example.com/oauth/token",
    const std::vector<std::string>& scopes = {"read", "write"})
{
   custom_oauth::Section section;
   section.key = key;
   section.name = name;
   section.clientId = clientId;
   section.clientSecret = clientSecret;
   section.authorizeUrl = authorizeUrl;
   section.tokenUrl = tokenUrl;
   section.scopes = scopes;
   return section;
}

} // namespace rstudio::server::oauth_integrations::tests

#endif // OAUTH_TESTS_HELPERS_HPP
