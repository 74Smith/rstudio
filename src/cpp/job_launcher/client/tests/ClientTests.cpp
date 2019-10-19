/*
 * ClientTests.cpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#include <client/LauncherClient.hpp>
#include <tests/TestThat.hpp>



namespace rstudio {
namespace job_launcher {

using namespace core;

test_context("ClientTests")
{
   test_that("Client error codes are unique")
   {
      Error clientError(client::errc::InvalidStatusCode, ERROR_LOCATION);
      Error sysError = systemError(boost::system::errc::operation_not_permitted, ERROR_LOCATION);
      CHECK(clientError.getCode() != sysError.getCode());
   }

   test_that("Client errors can be checked against")
   {
      Error clientError(client::errc::InvalidStatusCode, ERROR_LOCATION);
      Error clientError2(client::errc::InvalidResponse, ERROR_LOCATION);
      Error clientError3(client::errc::ObjectNotFound, ERROR_LOCATION);

      CHECK(clientError.getCode() == client::errc::InvalidStatusCode);
      CHECK(clientError2.getCode() == client::errc::InvalidResponse);
      CHECK(clientError3.getCode() == client::errc::ObjectNotFound);
   }
}

} // namespace job_launcher
} // namespace rstudio
