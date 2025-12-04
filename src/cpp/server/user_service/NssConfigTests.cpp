/*
 * NssConfigTests.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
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

#include "NssConfig.hpp"

#include <core/FileSerializer.hpp>

#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace server {
namespace user_service {
namespace nss {



using core::Error;
TEST(NssConfigTest, ValidConfigurationWithServerAddress) {

   const auto config = "server-address=http://localhost";
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, ValidConfigurationWithWhitespace) {

   const auto config = "server-address = http://localhost";
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, MissingValueForServerAddress) {

   const auto config = "server-address=";
   EXPECT_TRUE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, MissingKey) {

   const auto config = "=http://localhost";
   EXPECT_TRUE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, MissingKeyAndValue) {

   const auto config = "=";
   EXPECT_TRUE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, InvalidKey) {

   const auto config = "server-address = http://localhost\ninvalid-key=invalid-key";
   EXPECT_TRUE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, InvalidValue) {

   const auto config = "server-address=localhost";
   EXPECT_TRUE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, CommentsAreIgnored) {

   const auto config = "# This is a comment\n## This is a comment\nserver-address=http://localhost";
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, ValidConfigurationWithBothNssTokenPaths) {

   const auto config = "server-address=http://localhost"
                       "\nadmin-token-path=/etc/rstudio/tokens/admin"
                       "\nuser-token-path=/etc/rstudio/tokens/user";
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, ValidConfigurationWithOneNssTokenPath) {

   const auto config = "server-address=http://localhost"
                       "\nadmin-token-path=/etc/rstudio/tokens/admin";
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, MissingValuesForTokenPaths) {

   const auto config = "server-address=http://localhost"
                       "\nadmin-token-path="
                       "\nuser-token-path=";
   EXPECT_TRUE(rstudio::server::user_service::nss::validateWorkbenchConfig(config));
}

TEST(NssConfigTest, VerifyCertsDefaultsToTrue) {

   const auto config = "server-address=http://localhost";
   rstudio::server::user_service::nss::NssConfig nssConfig;
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(config, &nssConfig));
   EXPECT_TRUE(nssConfig.verifyCerts);
}

TEST(NssConfigTest, VerifyCertsWithWhitespace) {

   const auto config = "server-address=http://localhost"
                       "\nverify-ssl-certs= 1 ";
   rstudio::server::user_service::nss::NssConfig nssConfig;
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(config, &nssConfig));
   EXPECT_TRUE(nssConfig.verifyCerts);
}

TEST(NssConfigTest, NssConfigObjectIsSet) {

   const auto config = "server-address=http://localhost"
                       "\nadmin-token-path=/etc/rstudio/tokens/admin"
                       "\nuser-token-path=/etc/rstudio/tokens/user"
                       "\nverify-ssl-certs=0";
   rstudio::server::user_service::nss::NssConfig nssConfig;
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(config, &nssConfig));
   EXPECT_TRUE(nssConfig.serverAddress == "http://localhost");
   EXPECT_TRUE(nssConfig.adminTokenPath == "/etc/rstudio/tokens/admin");
   EXPECT_TRUE(nssConfig.userTokenPath == "/etc/rstudio/tokens/user");
   EXPECT_FALSE(nssConfig.verifyCerts);
}

TEST(NssConfigTest, NssConfigObjectGetsDefaultTokenPathsWhenNotSet) {

   const auto config = "server-address=http://localhost";
   rstudio::server::user_service::nss::NssConfig nssConfig;
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(config, &nssConfig));
   EXPECT_TRUE(nssConfig.serverAddress == "http://localhost");
   EXPECT_TRUE(nssConfig.adminTokenPath == kNssDefaultAdminTokenPath);
   EXPECT_TRUE(nssConfig.userTokenPath == kNssDefaultUserTokenPath);
}

TEST(NssConfigTest, NssConfigSerializationWorksAsExpected) {

   core::FilePath tmp;
   EXPECT_FALSE(core::FilePath::tempFilePath(".config", tmp));

   rstudio::server::user_service::nss::NssConfig nssConfig;
   nssConfig.serverAddress = "http://localhost";
   nssConfig.adminTokenPath = "/var/lib/rstudio-server/t1";
   nssConfig.userTokenPath = "/var/lib/rstudio-server/t2";
   nssConfig.verifyCerts = false;
   EXPECT_FALSE(writeConfig(tmp, nssConfig));

   const auto expected = "server-address=http://localhost\n"
                         "admin-token-path=/var/lib/rstudio-server/t1\n"
                         "user-token-path=/var/lib/rstudio-server/t2\n"
                         "verify-ssl-certs=0\n";

   std::string contents;
   EXPECT_FALSE(core::readStringFromFile(tmp, &contents));
   EXPECT_TRUE(contents == expected);

   NssConfig serialized;
   EXPECT_FALSE(rstudio::server::user_service::nss::validateWorkbenchConfig(contents, &serialized));
   EXPECT_TRUE(serialized.serverAddress == nssConfig.serverAddress);
   EXPECT_TRUE(serialized.adminTokenPath == nssConfig.adminTokenPath);
   EXPECT_TRUE(serialized.userTokenPath == nssConfig.userTokenPath);
   EXPECT_TRUE(serialized.verifyCerts == nssConfig.verifyCerts);
}

TEST(NssConfigTest, NsswitchConfigIsValid) {

   const auto config = "passwd: files pwb\n"
                       "group: files pwb\n"
                       "shadow: files pwb\n"
                       "hosts: files dns\n"
                       "networks: files\n"
                       "protocols: db files\n"
                       "services: db files\n"
                       "ethers: db files\n"
                       "rpc: db files\n"
                       "netgroup: nis";
   EXPECT_FALSE(validateNsswitchConfig(config));
}

TEST(NssConfigTest, NsswitchConfigWithActionsIsValid) {

   const auto config = "passwd: files [NOTFOUND=return] pwb\n"
                       "group: files [NOTFOUND=return] pwb\n"
                       "shadow: files pwb\n"
                       "hosts: files dns\n"
                       "networks: files\n"
                       "protocols: db files\n"
                       "services: db files\n"
                       "ethers: db files\n"
                       "rpc: db files\n"
                       "netgroup: nis";
   EXPECT_FALSE(validateNsswitchConfig(config));
}

TEST(NssConfigTest, NsswitchConfigWithMissingPasswdEntryIsInvalid) {

   const auto config = "passwd: files\n"
                       "group: files pwb\n"
                       "shadow: files pwb\n"
                       "hosts: files dns\n"
                       "networks: files\n"
                       "protocols: db files\n"
                       "services: db files\n"
                       "ethers: db files\n"
                       "rpc: db files\n"
                       "netgroup: nis";
   EXPECT_TRUE(validateNsswitchConfig(config));
}

TEST(NssConfigTest, NsswitchConfigWithMissingGroupEntryIsInvalid) {

   const auto config = "passwd: files pwb\n"
                       "group: files\n"
                       "shadow: files pwb\n"
                       "hosts: files dns\n"
                       "networks: files\n"
                       "protocols: db files\n"
                       "services: db files\n"
                       "ethers: db files\n"
                       "rpc: db files\n"
                       "netgroup: nis";
   EXPECT_TRUE(validateNsswitchConfig(config));
}

TEST(NssConfigTest, NsswitchConfigWithMissingShadowEntryIsInvalid) {

   const auto config = "passwd: files pwb\n"
                       "group: files pwb\n"
                       "shadow: files\n"
                       "hosts: files dns\n"
                       "networks: files\n"
                       "protocols: db files\n"
                       "services: db files\n"
                       "ethers: db files\n"
                       "rpc: db files\n"
                       "netgroup: nis";
   EXPECT_TRUE(validateNsswitchConfig(config));
}

TEST(NssConfigTest, NsswitchConfigWithMissingAllEntriesIsInvalid) {

   const auto config = "passwd: files\n"
                       "group: files\n"
                       "shadow: files\n"
                       "hosts: files dns\n"
                       "networks: files\n"
                       "protocols: db files\n"
                       "services: db files\n"
                       "ethers: db files\n"
                       "rpc: db files\n"
                       "netgroup: nis";
   EXPECT_TRUE(validateNsswitchConfig(config));
}

} // namespace nss
} // namespace user_service
} // namespace server
} // namespace rstudio
