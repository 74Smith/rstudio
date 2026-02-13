/*
 * RootPrefixTests.cpp
 *
 * Copyright (C) 2026 by Posit Software, PBC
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

#include "WorkbenchApi.hpp"

namespace rstudio {
namespace server {
namespace api {

// Tests for rootPrefixFromUrl, which extracts protocol://host[:port]
// from a full URL. Port is omitted for default ports (80, 443).

TEST(RootPrefixFromUrlTest, HttpWithCustomPort)
{
   EXPECT_EQ("http://localhost:8787",
      rootPrefixFromUrl("http://localhost:8787/path"));
}

TEST(RootPrefixFromUrlTest, HttpDefaultPortOmitted)
{
   EXPECT_EQ("http://example.com",
      rootPrefixFromUrl("http://example.com/path"));
}

TEST(RootPrefixFromUrlTest, HttpsDefaultPortOmitted)
{
   EXPECT_EQ("https://example.com",
      rootPrefixFromUrl("https://example.com/secure"));
}

TEST(RootPrefixFromUrlTest, HttpsWithCustomPort)
{
   EXPECT_EQ("https://server.example.com:9443",
      rootPrefixFromUrl("https://server.example.com:9443/api"));
}

TEST(RootPrefixFromUrlTest, IPv6WithCustomPort)
{
   EXPECT_EQ("http://[::1]:8787",
      rootPrefixFromUrl("http://[::1]:8787/path"));
}

TEST(RootPrefixFromUrlTest, IPv6DefaultPortOmitted)
{
   EXPECT_EQ("http://[::1]",
      rootPrefixFromUrl("http://[::1]/path"));
}

TEST(RootPrefixFromUrlTest, IPv6HttpsDefaultPortOmitted)
{
   EXPECT_EQ("https://[::1]",
      rootPrefixFromUrl("https://[::1]/secure"));
}

TEST(RootPrefixFromUrlTest, IPv6FullAddressWithPort)
{
   EXPECT_EQ("https://[2001:db8::1]:9443",
      rootPrefixFromUrl("https://[2001:db8::1]:9443/api/v1"));
}

} // namespace api
} // namespace server
} // namespace rstudio
