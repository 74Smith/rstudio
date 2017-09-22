/*
 * ConfigTests.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <boost/filesystem.hpp>

#include <spawner/SpawnerConfig.hpp>
#include <tests/TestThat.hpp>

namespace rstudio {
namespace spawner {

context("ConfigTests")
{  
   test_that("Parsing fails if file does not exist")
   {
      FileConfig config("/non-existent-directory/non-existent-file");
      bool success = config.read() ? false: true;
      REQUIRE_FALSE(success);
   }

   test_that("Parsing fails if missing Server section")
   {
      std::string exePath = boost::filesystem::current_path().string();
      std::string configStr =
            "[Cluster]\n"
            "type=Local\n"
            "exe=" + exePath + "\n"
            "name=Local Cluster\n"
            "allowed-groups=wheel,root,fakegroup\n";

      MemoryConfig config(configStr);
      bool success = config.read() ? false : true;
      REQUIRE_FALSE(success);
   }

   test_that("Parsing fails if missing required Server param")
   {
      std::string exePath = boost::filesystem::current_path().string();
      std::string configStr =
            "[Server]\n"
            "admin-users=root\n"
            "enable-debug-logging=1\n"
            "scratch-path=" + exePath + "\n"
            "[Cluster]\n"
            "type=Local\n"
            "exe=" + exePath + "\n"
            "name=Local Cluster\n"
            "allowed-groups=wheel,root,fakegroup\n";

      MemoryConfig config(configStr);
      bool success = config.read() ? false : true;
      REQUIRE_FALSE(success);
   }

   test_that("Parsing fails if no clusters specified")
   {
      std::string exePath = boost::filesystem::current_path().string();
      std::string configStr =
            "[Server]\n"
            "address=127.0.0.1\n"
            "port=5559\n"
            "admin-users=root\n"
            "enable-debug-logging=1\n"
            "scratch-path=" + exePath + "\n";

      MemoryConfig config(configStr);
      bool success = config.read() ? false : true;
      REQUIRE_FALSE(success);
   }

   test_that("Parsing fails if missing required Cluster param")
   {
      std::string exePath = boost::filesystem::current_path().string();
      std::string configStr =
            "[Server]\n"
            "address=127.0.0.1\n"
            "port=5559"
            "admin-users=root\n"
            "enable-debug-logging=1\n"
            "scratch-path=" + exePath + "\n"
            "[Cluster]\n"
            "type=Local\n"
            "name=Local Cluster\n"
            "allowed-groups=wheel,root,fakegroup\n";

      MemoryConfig config(configStr);
      bool success = config.read() ? false : true;
      REQUIRE_FALSE(success);
   }

   test_that("Parsing correctly constructs config object")
   {
      std::string exePath = boost::filesystem::current_path().string();
      std::string validConfig =
            "[Server]\n"
            "address=127.0.0.1\n"
            "port=5559\n"
            "server-user=bbobthornton\n"
            "admin-users=root\n"
            "enable-debug-logging=1\n"
            "scratch-path=" + exePath + "\n"
            "[Cluster]\n"
            "type=Local\n"
            "exe=" + exePath + "\n"
            "name=Local Cluster\n"
            "allowed-groups=wheel,root,fakegroup\n"
            "[Cluster]\n"
            "type=LSF\n"
            "exe=" + exePath + "\n"
            "name=Engineering Cluster\n";

      MemoryConfig config(validConfig);
      bool success = config.read() ? false : true;
      REQUIRE(success);

      CHECK(config.address() == "127.0.0.1");
      CHECK(config.port() == "5559");
      CHECK(config.serverUser() == "bbobthornton");
      CHECK(config.adminUsers().size() == 1);
      CHECK(config.adminUsers().count("root") == 1);
      CHECK(config.enableDebugLogging() == true);
      CHECK(config.clusters().at(0)->type() == "Local");
      CHECK(config.clusters().at(0)->pluginFile().exists());
      CHECK(config.clusters().at(0)->name() == "Local Cluster");
      CHECK(config.clusters().at(0)->allowedGroups().size() == 3);
      CHECK(config.clusters().at(1)->type() == "LSF");
      CHECK(config.clusters().at(1)->pluginFile().exists());
      CHECK(config.clusters().at(1)->name() == "Engineering Cluster");
      CHECK(config.clusters().at(1)->allowedGroups().size() == 0);
   }
}

} // namespace spawner
} // namespace rstudio
