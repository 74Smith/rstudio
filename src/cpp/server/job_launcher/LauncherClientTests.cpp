/*
 * LauncherClientTests.cpp
 *
 * Copyright (C) 2026 by Posit Software, PBC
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

#include <gtest/gtest.h>
#include "LauncherClient.hpp"

namespace rstudio {
namespace job_launcher {
namespace client {

// ---------------------------------------------------------------------------
// compareIpAddresses() tests
// ---------------------------------------------------------------------------

TEST(CompareIpAddressesTest, Ipv4BeforeIpv6WhenPreferIpv4)
{
   EXPECT_TRUE(compareIpAddresses("10.0.0.1", "::1", false));
}

TEST(CompareIpAddressesTest, Ipv6NotBeforeIpv4WhenPreferIpv4)
{
   EXPECT_FALSE(compareIpAddresses("::1", "10.0.0.1", false));
}

TEST(CompareIpAddressesTest, Ipv6BeforeIpv4WhenPreferIpv6)
{
   EXPECT_TRUE(compareIpAddresses("::1", "10.0.0.1", true));
}

TEST(CompareIpAddressesTest, Ipv4NotBeforeIpv6WhenPreferIpv6)
{
   EXPECT_FALSE(compareIpAddresses("10.0.0.1", "::1", true));
}

TEST(CompareIpAddressesTest, SameFamilyLexicographic)
{
   EXPECT_TRUE(compareIpAddresses("10.0.0.1", "10.0.0.2", false));
   EXPECT_FALSE(compareIpAddresses("10.0.0.2", "10.0.0.1", false));
}

TEST(CompareIpAddressesTest, SameFamilyIpv6Lexicographic)
{
   EXPECT_TRUE(compareIpAddresses("::1", "::2", true));
   EXPECT_FALSE(compareIpAddresses("::2", "::1", true));
}

TEST(CompareIpAddressesTest, EqualAddressesReturnFalse)
{
   EXPECT_FALSE(compareIpAddresses("10.0.0.1", "10.0.0.1", false));
   EXPECT_FALSE(compareIpAddresses("::1", "::1", true));
}

TEST(CompareIpAddressesTest, InvalidIp1SortsToBack)
{
   EXPECT_FALSE(compareIpAddresses("not-an-ip", "10.0.0.1", false));
}

TEST(CompareIpAddressesTest, InvalidIp2SortsToBack)
{
   EXPECT_TRUE(compareIpAddresses("10.0.0.1", "not-an-ip", false));
}

TEST(CompareIpAddressesTest, BothInvalidReturnsFalse)
{
   EXPECT_FALSE(compareIpAddresses("bad1", "bad2", false));
}

// ---------------------------------------------------------------------------
// sortIpAddresses() tests
// ---------------------------------------------------------------------------

TEST(SortIpAddressesTest, PreferIpv4SortsCorrectly)
{
   std::vector<std::string> addrs = {"::1", "10.0.0.2", "2001:db8::1", "10.0.0.1"};
   sortIpAddresses(addrs, false);

   // IPv4 addresses should come first, then IPv6, each group sorted
   ASSERT_EQ(addrs.size(), 4u);
   EXPECT_EQ(addrs[0], "10.0.0.1");
   EXPECT_EQ(addrs[1], "10.0.0.2");
   EXPECT_EQ(addrs[2], "2001:db8::1");
   EXPECT_EQ(addrs[3], "::1");
}

TEST(SortIpAddressesTest, PreferIpv6SortsCorrectly)
{
   std::vector<std::string> addrs = {"10.0.0.1", "::1", "10.0.0.2", "2001:db8::1"};
   sortIpAddresses(addrs, true);

   // IPv6 addresses should come first, then IPv4, each group sorted
   ASSERT_EQ(addrs.size(), 4u);
   EXPECT_EQ(addrs[0], "2001:db8::1");
   EXPECT_EQ(addrs[1], "::1");
   EXPECT_EQ(addrs[2], "10.0.0.1");
   EXPECT_EQ(addrs[3], "10.0.0.2");
}

TEST(SortIpAddressesTest, AllSameFamily)
{
   std::vector<std::string> addrs = {"10.0.0.3", "10.0.0.1", "10.0.0.2"};
   sortIpAddresses(addrs, false);

   EXPECT_EQ(addrs[0], "10.0.0.1");
   EXPECT_EQ(addrs[1], "10.0.0.2");
   EXPECT_EQ(addrs[2], "10.0.0.3");
}

TEST(SortIpAddressesTest, EmptyVector)
{
   std::vector<std::string> addrs;
   sortIpAddresses(addrs, false);
   EXPECT_TRUE(addrs.empty());
}

TEST(SortIpAddressesTest, SingleElement)
{
   std::vector<std::string> addrs = {"10.0.0.1"};
   sortIpAddresses(addrs, false);
   EXPECT_EQ(addrs[0], "10.0.0.1");
}

} // namespace client
} // namespace job_launcher
} // namespace rstudio
