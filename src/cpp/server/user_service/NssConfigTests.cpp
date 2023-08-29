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

namespace rstudio {
namespace server {
namespace user_service {
namespace nss {

test_context("NssConfig Tests")
{
   test_that("Valid configuration")
   {
      const auto config = "server-address=http://localhost\nadmin-token-path=/"
                          "tmp/admin-token\nuser-token-path=/tmp/user-token";
      expect_false(validateConfig(config));
   }

   test_that("Valid configuration with whitespace")
   {
      const auto config = "server-address = http://localhost";
      expect_false(validateConfig(config));
   }

   test_that("Missing value")
   {
      const auto config = "server-address=";
      expect_true(validateConfig(config));
   }

   test_that("Missing key")
   {
      const auto config = "=http://localhost";
      expect_true(validateConfig(config));
   }

   test_that("Missing key and value")
   {
      const auto config = "=";
      expect_true(validateConfig(config));
   }

   test_that("Invalid key")
   {
      const auto config = "server-address = http://localhost\ninvalid-key=invalid-key";
      expect_true(validateConfig(config));
   }

   test_that("Invalid value")
   {
      const auto config = "server-address=localhost";
      expect_true(validateConfig(config));
   }

   test_that("Comments are ignored")
   {
      const auto config = "# This is a comment\n## This is a comment\nserver-address=http://localhost";
      expect_false(validateConfig(config));
   }
}

} // namespace nss
} // namespace user_service
} // namespace server
} // namespace rstudio
