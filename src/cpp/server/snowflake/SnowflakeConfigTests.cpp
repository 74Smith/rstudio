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

#include <gtest/gtest.h>
#include "SnowflakeConfig.hpp"

namespace rstudio {
namespace server {
namespace snowflake {

TEST(SnowflakeConfigTest, ValidConfigurationLoads)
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
   EXPECT_FALSE(errors);

   const auto accounts = config.getAccounts();
   EXPECT_TRUE(accounts.size() == 1);
   auto it = accounts.begin();
   for (; it != accounts.end(); ++it)
   {
      const SnowflakeAccount& account = *it;
      EXPECT_TRUE(account.displayName == expectedAccount.displayName);
      EXPECT_TRUE(account.accountId == expectedAccount.accountId);
      EXPECT_TRUE(account.client.id == expectedAccount.client.id);
      EXPECT_TRUE(account.client.secret == expectedAccount.client.secret);
   }
}

TEST(SnowflakeConfigTest, ValidConfigWithMultipleAccountsLoads)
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
   EXPECT_FALSE(errors);

   const auto accounts = config.getAccounts();
   EXPECT_TRUE(accounts.size() == 2);
   auto it = accounts.begin();
   for (; it != accounts.end(); ++it)
   {
      const SnowflakeAccount& account = *it;
      if (account.accountId == expectedAccount1.accountId)
      {
         EXPECT_TRUE(account.displayName == expectedAccount1.displayName);
         EXPECT_TRUE(account.client.id == expectedAccount1.client.id);
         EXPECT_TRUE(account.client.secret == expectedAccount1.client.secret);
      }
      else if (account.accountId == expectedAccount2.accountId)
      {
         EXPECT_TRUE(account.displayName == expectedAccount2.displayName);
         EXPECT_TRUE(account.client.id == expectedAccount2.client.id);
         EXPECT_TRUE(account.client.secret == expectedAccount2.client.secret);
      }
   }
}

TEST(SnowflakeConfigTest, InvalidConfigWithBadParameterFailsToLoad)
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
   EXPECT_TRUE(errors);
}

TEST(SnowflakeConfigTest, InvalidConfigWithMissingAccountParameterFailsToLoad)
{
   std::string testConfig = R"(
[partner-account]
name=Partner Account
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

   SnowflakeConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(errors);
}

TEST(SnowflakeConfigTest, InvalidConfigWithMissingClientIdFailsToLoad)
{
   std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

   SnowflakeConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(errors);
}

TEST(SnowflakeConfigTest, InvalidConfigWithMissingClientSecretFailsToLoad)
{
   std::string testConfig = R"(
[partner-account]
name=Partner Account
account=duloftf-posit_software_pbc
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
)";

   SnowflakeConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_TRUE(errors);
}

TEST(SnowflakeConfigTest, InvalidConfigWithEmptyAccountParameterFailsToLoad)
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
   EXPECT_TRUE(errors);
}

TEST(SnowflakeConfigTest, InvalidConfigWithEmptyClientIdFailsToLoad)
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
   EXPECT_TRUE(errors);
}

TEST(SnowflakeConfigTest, InvalidConfigWithEmptyClientSecretFailsToLoad)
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
   EXPECT_TRUE(errors);
}

TEST(SnowflakeConfigTest, CanAddAccount)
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
   EXPECT_FALSE(errors);

   SnowflakeAccount newAccount(
      "duloftf-posit_software_pbc_2",
      "9c17476e-93e3-4351-bf48-afdebf4f3327",
      "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f",
      "Partner Account 2");

   const auto error = config.addAccount(newAccount);
   EXPECT_FALSE(error);

   const auto accounts = config.getAccounts();
   EXPECT_TRUE(accounts.size() == 2);
   auto it = accounts.begin();
   for (; it != accounts.end(); ++it)
   {
      const SnowflakeAccount& account = *it;
      if (account.accountId == newAccount.accountId)
      {
         EXPECT_TRUE(account.displayName == newAccount.displayName);
         EXPECT_TRUE(account.client.id == newAccount.client.id);
         EXPECT_TRUE(account.client.secret == newAccount.client.secret);
      }
   }
}

TEST(SnowflakeConfigTest, CannotAddDuplicateAccount)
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
   EXPECT_FALSE(errors);

   SnowflakeAccount newAccount(
      "duloftf-posit_software_pbc",
      "9c17476e-93e3-4351-bf48-afdebf4f3327",
      "8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f",
      "Partner Account 2");

   const auto error = config.addAccount(newAccount);
   EXPECT_TRUE(error);
}

TEST(SnowflakeConfigTest, DisplayNameIsConstructedFromAccountIdWhenNotProvided)
{
   std::string testConfig = R"(
[partner-account]
account=duloftf-posit_software_pbc
client-id=9c17476e-93e3-4351-bf48-afdebf4f3327
client-secret=8f0d1e4d-b8f4-4f45-bbd2-056af2dd561f
)";

   SnowflakeConfig config;
   const auto errors = config.load(testConfig);
   EXPECT_FALSE(errors);

   const auto accounts = config.getAccounts();
   EXPECT_TRUE(accounts.size() == 1);
   auto it = accounts.begin();
   const SnowflakeAccount& account = *it;
   EXPECT_TRUE(account.displayName == "POSIT_SOFTWARE_PBC");
}

TEST(SnowflakeConfigTest, CannotHaveDuplicateSectionHeaders)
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
   EXPECT_TRUE(errors);

   const auto accounts = config.getAccounts();
   EXPECT_TRUE(accounts.size() == 0);
}

} // namespace snowflake
} // namespace server
} // namespace rstudio