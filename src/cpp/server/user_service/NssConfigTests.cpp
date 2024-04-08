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

#include <tests/TestThat.hpp>

#include "NssConfig.hpp"

#include <core/FileSerializer.hpp>

#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace server {
namespace user_service {
namespace nss {

test_context("NssConfig Tests")
{
   test_that("Valid configuration with server-address")
   {
      const auto config = "server-address=http://localhost";
      expect_false(validateWorkbenchConfig(config));
   }

   test_that("Valid configuration with whitespace")
   {
      const auto config = "server-address = http://localhost";
      expect_false(validateWorkbenchConfig(config));
   }

   test_that("Missing value for server-address")
   {
      const auto config = "server-address=";
      expect_true(validateWorkbenchConfig(config));
   }

   test_that("Missing key")
   {
      const auto config = "=http://localhost";
      expect_true(validateWorkbenchConfig(config));
   }

   test_that("Missing key and value")
   {
      const auto config = "=";
      expect_true(validateWorkbenchConfig(config));
   }

   test_that("Invalid key")
   {
      const auto config = "server-address = http://localhost\ninvalid-key=invalid-key";
      expect_true(validateWorkbenchConfig(config));
   }

   test_that("Invalid value")
   {
      const auto config = "server-address=localhost";
      expect_true(validateWorkbenchConfig(config));
   }

   test_that("Comments are ignored")
   {
      const auto config = "# This is a comment\n## This is a comment\nserver-address=http://localhost";
      expect_false(validateWorkbenchConfig(config));
   }

   test_that("Valid configuration with both nss token paths")
   {
      const auto config = "server-address=http://localhost"
                          "\nadmin-token-path=/etc/rstudio/tokens/admin"
                          "\nuser-token-path=/etc/rstudio/tokens/user";
      expect_false(validateWorkbenchConfig(config));
   }

   test_that("Valid configuration with one nss token paths")
   {
      const auto config = "server-address=http://localhost"
                          "\nadmin-token-path=/etc/rstudio/tokens/admin";
      expect_false(validateWorkbenchConfig(config));
   }

   test_that("Missing values for token paths")
   {
      const auto config = "server-address=http://localhost"
                          "\nadmin-token-path="
                          "\nuser-token-path=";
      expect_true(validateWorkbenchConfig(config));
   }

   test_that("Verify certs defaults to true")
   {
      const auto config = "server-address=http://localhost";
      NssConfig nssConfig;
      expect_false(validateWorkbenchConfig(config, &nssConfig));
      expect_true(nssConfig.verifyCerts);
   }

   test_that("Verify certs with whitespace")
   {
      const auto config = "server-address=http://localhost"
                          "\nverify-ssl-certs= 1 ";
      NssConfig nssConfig;
      expect_false(validateWorkbenchConfig(config, &nssConfig));
      expect_true(nssConfig.verifyCerts);
   }

   test_that("NssConfig object is set")
   {
      const auto config = "server-address=http://localhost"
                          "\nadmin-token-path=/etc/rstudio/tokens/admin"
                          "\nuser-token-path=/etc/rstudio/tokens/user"
                          "\nverify-ssl-certs=0";
      NssConfig nssConfig;
      expect_false(validateWorkbenchConfig(config, &nssConfig));
      expect_true(nssConfig.serverAddress == "http://localhost");
      expect_true(nssConfig.adminTokenPath == "/etc/rstudio/tokens/admin");
      expect_true(nssConfig.userTokenPath == "/etc/rstudio/tokens/user");
      expect_false(nssConfig.verifyCerts);
   }

   test_that("NssConfig object given default token paths when not explicitly set")
   {
      const auto config = "server-address=http://localhost";
      NssConfig nssConfig;
      expect_false(validateWorkbenchConfig(config, &nssConfig));
      expect_true(nssConfig.serverAddress == "http://localhost");
      expect_true(nssConfig.adminTokenPath == kNssDefaultAdminTokenPath);
      expect_true(nssConfig.userTokenPath == kNssDefaultUserTokenPath);
   }
   
   test_that("NssConfig serialization works as expected")
   {
      core::FilePath tmp;
      expect_false(core::FilePath::tempFilePath(".config", tmp));

      NssConfig nssConfig;
      nssConfig.serverAddress = "http://localhost";
      nssConfig.adminTokenPath = "/var/lib/rstudio-server/t1";
      nssConfig.userTokenPath = "/var/lib/rstudio-server/t2";
      nssConfig.verifyCerts = false;
      expect_false(writeConfig(tmp, nssConfig));

      const auto expected = "server-address=http://localhost\n"
                            "admin-token-path=/var/lib/rstudio-server/t1\n"
                            "user-token-path=/var/lib/rstudio-server/t2\n"
                            "verify-ssl-certs=0\n";

      std::string contents;
      expect_false(core::readStringFromFile(tmp, &contents));
      expect_true(contents == expected);

      NssConfig serialized;
      expect_false(validateWorkbenchConfig(contents, &serialized));
      expect_true(serialized.serverAddress == nssConfig.serverAddress);
      expect_true(serialized.adminTokenPath == nssConfig.adminTokenPath);
      expect_true(serialized.userTokenPath == nssConfig.userTokenPath);
      expect_true(serialized.verifyCerts == nssConfig.verifyCerts);
   }

   test_that("nsswitch config is valid")
   {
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
      expect_false(validateNsswitchConfig(config));
   }

   test_that("nsswitch config with actions is valid")
   {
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
      expect_false(validateNsswitchConfig(config));
   }

   test_that("nsswitch config with missing passwd entry is invalid")
   {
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
      expect_true(validateNsswitchConfig(config));
   }

   test_that("nsswitch config with missing group entry is invalid")
   {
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
      expect_true(validateNsswitchConfig(config));
   }

   test_that("nsswitch config with missing shadow entry is invalid")
   {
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
      expect_true(validateNsswitchConfig(config));
   }

   test_that("nsswitch config with missing passwd, group, and shadow entries is invalid")
   {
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
      expect_true(validateNsswitchConfig(config));
   }
}

} // namespace nss
} // namespace user_service
} // namespace server
} // namespace rstudio
