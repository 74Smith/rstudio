/*
 * HttpUtilTests.cpp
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

#include <tests/TestThat.hpp>

#include <core/http/Util.hpp>

namespace rstudio {
namespace core {
namespace http {
namespace util {

context("HttpUtil Tests")
{
   test_that("Can parse simple url")
   {
      std::string url = "http://www.google.com";

      std::string protocol;
      std::string host;
      std::string port;
      std::string path;
      std::string queryString;

      expect_true(parseUrl(url, &protocol, &host, &port, &path, &queryString));
      expect_true(protocol == "http");
      expect_true(host == "www.google.com");
      expect_true(port == "80");
      expect_true(path == std::string());
      expect_true(queryString == std::string());
   }
   
   test_that("Can parse url with port")
   {
      std::string url = "http://test.localhost:5235";

      std::string protocol;
      std::string host;
      std::string port;
      std::string path;
      std::string queryString;

      expect_true(parseUrl(url, &protocol, &host, &port, &path, &queryString));
      expect_true(protocol == "http");
      expect_true(host == "test.localhost");
      expect_true(port == "5235");
      expect_true(path == std::string());
      expect_true(queryString == std::string());
   }

   test_that("Can parse url with path")
   {
      std::string url = "http://google.com/search";

      std::string protocol;
      std::string host;
      std::string port;
      std::string path;
      std::string queryString;

      expect_true(parseUrl(url, &protocol, &host, &port, &path, &queryString));
      expect_true(protocol == "http");
      expect_true(host == "google.com");
      expect_true(port == "80");
      expect_true(path == "/search");
      expect_true(queryString == std::string());
   }

   test_that("Can parse url with query string")
   {
      std::string url = "http://google.com/search?term=happy&term=dog";

      std::string protocol;
      std::string host;
      std::string port;
      std::string path;
      std::string queryString;

      expect_true(parseUrl(url, &protocol, &host, &port, &path, &queryString));
      expect_true(protocol == "http");
      expect_true(host == "google.com");
      expect_true(port == "80");
      expect_true(path == "/search");
      expect_true(queryString == "?term=happy&term=dog");
   }

   test_that("Can parse complex url")
   {
      std::string url = "https://localhost:9987/a/long/path/?term=happy&term=dog";

      std::string protocol;
      std::string host;
      std::string port;
      std::string path;
      std::string queryString;

      expect_true(parseUrl(url, &protocol, &host, &port, &path, &queryString));
      expect_true(protocol == "https");
      expect_true(host == "localhost");
      expect_true(port == "9987");
      expect_true(path == "/a/long/path/");
      expect_true(queryString == "?term=happy&term=dog");
   }

   test_that("Bad urls return parse failure")
   {
      std::string url = "127.0.0.1";

      std::string protocol;
      std::string host;
      std::string port;
      std::string path;
      std::string queryString;

      expect_false(parseUrl(url, &protocol, &host, &port, &path, &queryString));
   }
}

} // end namespace util
} // end namespace http
} // end namespace core
} // end namespace rstudio
