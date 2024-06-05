/*
 * SnowflakeConfigTests.cpp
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
#include "SnowflakeConfig.hpp"

namespace rstudio {
namespace server {
namespace snowflake {

test_context("Snowflake Config Tests")
{
   test_that("Valid configuration can be loaded")
   {
      SnowflakeAccount expectedAccount(
         "duloftf-posit_software_pbc",
         "9c17476e-93e3-4351-bf48-afdebf4f3327",
         "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f",
         "Partner Account");

      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);

      const auto accounts = config.getAccounts();
      expect_equal(accounts.size(), 1);
      auto it = accounts.begin();
      for (; it != accounts.end(); ++it)
      {
         const SnowflakeAccount& account = *it;
         expect_equal(account.displayName, expectedAccount.displayName);
         expect_equal(account.accountId, expectedAccount.accountId);
         expect_equal(account.client.id, expectedAccount.client.id);
         expect_equal(account.client.secret, expectedAccount.client.secret);
      }
   }

   test_that("Valid config with multiple accounts can be loaded")
   {
      SnowflakeAccount expectedAccount1(
         "duloftf-posit_software_pbc",
         "45e11c54-4ba1-44a9-8868-967ff7038d53",
         "89f82827-cf97-4a89-a326-ec1c5304bf0f",
         "Partner Account");

      SnowflakeAccount expectedAccount2(
         "duloftf-posit_software_pbc_2",
         "9c17476e-93e3-4351-bf48-afdebf4f3327",
         "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f",
         "Partner Account 2");

      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-id=45e11c54-4ba1-44a9-8868-967ff7038d53
client-secret=89f82827-cf97-4a89-a326-ec1c5304bf0f

[partner-account-2]
name=Partner Account 2
account=duloftf-posit_software_pbc_2
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);

      const auto accounts = config.getAccounts();
      expect_equal(accounts.size(), 2);
      auto it = accounts.begin();
      for (; it != accounts.end(); ++it)
      {
         const SnowflakeAccount& account = *it;
         if (account.accountId == expectedAccount1.accountId)
         {
            expect_equal(account.displayName, expectedAccount1.displayName);
            expect_equal(account.client.id, expectedAccount1.client.id);
            expect_equal(account.client.secret, expectedAccount1.client.secret);
         }
         else if (account.accountId == expectedAccount2.accountId)
         {
            expect_equal(account.displayName, expectedAccount2.displayName);
            expect_equal(account.client.id, expectedAccount2.client.id);
            expect_equal(account.client.secret, expectedAccount2.client.secret);
         }
      }
   }

   test_that("Invalid configuration fails to load: bad parameter")
   {
      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
some-param=bad
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Invalid configuration fails to load: missing account parameter")
   {
      std::string testConfig = R"(
[partner-account]
name=Partner Account
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Invalid configuration fails to load: missing client-id parameter")
   {
      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Invalid configuration fails to load: missing client-secret parameter")
   {
      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Invalid configuration fails to load: empty account parameter")
   {
      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Invalid configuration fails to load: empty client-id parameter")
   {
      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-id=
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Invalid configuration fails to load: empty client-secret parameter")
   {
      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);
   }

   test_that("Can add an account")
   {
      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);

      SnowflakeAccount newAccount(
         "duloftf-posit_software_pbc_2",
         "9c17476e-93e3-4351-bf48-afdebf4f3327",
         "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f",
         "Partner Account 2");

      const auto error = config.addAccount(newAccount);
      expect_true(!error);

      const auto accounts = config.getAccounts();
      expect_equal(accounts.size(), 2);
      auto it = accounts.begin();
      for (; it != accounts.end(); ++it)
      {
         const SnowflakeAccount& account = *it;
         if (account.accountId == newAccount.accountId)
         {
            expect_equal(account.displayName, newAccount.displayName);
            expect_equal(account.client.id, newAccount.client.id);
            expect_equal(account.client.secret, newAccount.client.secret);
         }
      }
   
   }

   test_that("Cannot add duplicate account")
   {
      std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);

      SnowflakeAccount newAccount(
         "duloftf-posit_software_pbc",
         "9c17476e-93e3-4351-bf48-afdebf4f3327",
         "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f",
         "Partner Account 2");

      const auto error = config.addAccount(newAccount);
      expect_true(error);
   }

   test_that("When displayName not provided, it is constructed from account id")
   {
      std::string testConfig = R"(
[partner-account]
account=duloftf-posit_software_pbc
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(!errors);

      const auto accounts = config.getAccounts();
      expect_equal(accounts.size(), 1);
      auto it = accounts.begin();
      const SnowflakeAccount& account = *it;
      expect_equal(account.displayName, "POSIT_SOFTWARE_PBC");
      
   }

   test_that("Cannot have duplicate section headers")
   {
      std::string testConfig = R"(
[pwb-dev-localhost]
account=duloftf-posit_software_pbc_dev
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f

[pwb-dev-localhost]
account=duloftf-posit_software_pbc_dev_2
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

      SnowflakeConfig config;
      const auto errors = config.load(testConfig);
      expect_true(errors);

      const auto accounts = config.getAccounts();
      expect_equal(accounts.size(), 0);
   }
}

} // namespace snowflake
} // namespace server
} // namespace rstudio
