/*
 * SessionPackageRepoTests.cpp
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

#include "SessionPackageRepo.hpp"

namespace rstudio {
namespace session {

const std::string defaultPPMRepo = "https://packagemanager.posit.co/cran";

test_context("SessionPackageRepo getP3MLinuxCodename Tests")
{
   test_that("getP3MLinuxCodename returns empty string")
   {
      const auto id = "";
      const auto version = "";
      const auto versionCodename = "";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), "");
   }
   test_that("getP3MLinuxCodename returns empty string for unknown distribution")
   {
      const auto id = "unknown";
      const auto version = "1.0";
      const auto versionCodename = "unknown";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), "");
   }

   test_that("getP3MLinuxCodename returns correct name for Ubuntu")
   {
      const auto id = "ubuntu";
      const auto version = "20.04";
      const auto versionCodename = "focal";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), versionCodename);
   }

   test_that("getP3MLinuxCodename returns correct name for Debian")
   {
      const auto id = "debian";
      const auto version = "11";
      const auto versionCodename = "bookworm";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), versionCodename);
   }

   test_that("getP3MLinuxCodename returns correct name for RHEL")
   {
      const auto id = "rhel";
      const auto version = "8.3";
      const auto versionCodename = "";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), "rhel8");
   }

   test_that("getP3MLinuxCodename returns correct name for RHEL with major version")
   {
      const auto id = "rhel";
      const auto version = "9";
      const auto versionCodename = "";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), "rhel9");
   }

   test_that("getP3MLinuxCodename returns correct name for SLES")
   {
      const auto id = "sles";
      const auto version = "15.5";
      const auto versionCodename = "";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), "sles155");
   }

   test_that("getP3MLinuxCodename returns correct name for openSUSE with major version")
   {
      const auto id = "opensuse-leap";
      const auto version = "15";
      const auto versionCodename = "";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), "opensuse15");
   }

   test_that("getP3MLinuxCodename returns correct name for openSUSE")
   {
      const auto id = "opensuse-leap";
      const auto version = "15.5";
      const auto versionCodename = "";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), "opensuse155");
   }

   test_that("getP3MLinuxCodename returns correct name for openSUSE with major version")
   {
      const auto id = "opensuse-leap";
      const auto version = "15";
      const auto versionCodename = "";
      expect_equal(getP3MLinuxCodename(id, version, versionCodename), "opensuse15");
   }

}

test_context("SessionPackageRepo getP3MLinuxRepo Tests")
{
   test_that("getP3MLinuxRepo returns generic repo for empty Linux name")
   {
      const auto linuxName = "";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/latest");
   }

   test_that("getP3MLinuxRepo returns generic repo for unknown Linux name")
   {
      const auto linuxName = "unknown";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for Ubuntu 20")
   {
      const auto linuxName = "focal";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/focal/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for Ubuntu 22")
   {
      const auto linuxName = "jammy";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/jammy/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for Ubuntu 24")
   {
      const auto linuxName = "noble";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/noble/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for Debian 11")
   {
      const auto linuxName = "bookworm";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/bookworm/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for Debian 12")
   {
      const auto linuxName = "bullseye";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/bullseye/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for RHEL 8")
   {
      const auto linuxName = "rhel8";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/centos8/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for RHEL 9")
   {
      const auto linuxName = "rhel9";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/rhel9/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for SLES 15 SP 5")
   {
      const auto linuxName = "sles155";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/opensuse155/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for SLES 15 SP 6")
   {
      const auto linuxName = "sles156";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/opensuse156/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for openSUSE 15.5")
   {
      const auto linuxName = "opensuse155";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/opensuse155/latest");
   }

   test_that("getP3MLinuxRepo returns correct repo for openSUSE 15.6")
   {
      const auto linuxName = "opensuse156";
      expect_equal(getP3MLinuxRepo(linuxName, defaultPPMRepo), "https://packagemanager.posit.co/cran/__linux__/opensuse156/latest");
   }
}

test_context("SessionPackageRepo parseOsReleaseContent Tests")
{
   test_that("parseOsReleaseContent returns empty strings for empty content")
   {
      const auto content = "";
      std::string id, version, versionCodename;
      std::tie(id, version, versionCodename) = parseOsReleaseContent(content);
      expect_true(id.empty());
      expect_true(version.empty());
      expect_true(versionCodename.empty());
   }

   test_that("parseOsReleaseContent returns correct values for unquoted content")
   {
      std::string content = R"(
ID=ubuntu
VERSION_ID=20.04
VERSION_CODENAME=focal
)";
      std::string id, version, versionCodename;
      std::tie(id, version, versionCodename) = parseOsReleaseContent(content);
      expect_equal(id, "ubuntu");
      expect_equal(version, "20.04");
      expect_equal(versionCodename, "focal");
   }

   test_that("parseOsReleaseContent returns correct values for quoted content")
   {
            std::string content = R"(
ID="rhel"
VERSION_ID="9.5"
VERSION_CODENAME="rhel9"
)";
      std::string id, version, versionCodename;
      std::tie(id, version, versionCodename) = parseOsReleaseContent(content);
      expect_equal(id, "rhel");
      expect_equal(version, "9.5");
      expect_equal(versionCodename, "rhel9");
   }
}

} // namespace session
} // namespace rstudio
