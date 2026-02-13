/*
 * LoadBalancerTests.cpp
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
#include "LoadBalancer.hpp"

namespace rstudio {
namespace server {
namespace load_balancer {

TEST(ExtractForwardedIpsTest, EmptyString)
{
   auto ips = extractForwardedIps("");
   EXPECT_TRUE(ips.empty());
}

TEST(ExtractForwardedIpsTest, SingleIPv4)
{
   auto ips = extractForwardedIps("for=192.168.1.1");
   ASSERT_EQ(ips.size(), 1u);
   EXPECT_EQ(ips[0], "192.168.1.1");
}

TEST(ExtractForwardedIpsTest, SingleIPv6QuotedBracketed)
{
   auto ips = extractForwardedIps("for=\"[2001:db8::1]\"");
   ASSERT_EQ(ips.size(), 1u);
   EXPECT_EQ(ips[0], "2001:db8::1");
}

TEST(ExtractForwardedIpsTest, SingleIPv6BracketedOnly)
{
   auto ips = extractForwardedIps("for=[2001:db8::1]");
   ASSERT_EQ(ips.size(), 1u);
   EXPECT_EQ(ips[0], "2001:db8::1");
}

TEST(ExtractForwardedIpsTest, IPv6LoopbackQuoted)
{
   auto ips = extractForwardedIps("for=\"[::1]\"");
   ASSERT_EQ(ips.size(), 1u);
   EXPECT_EQ(ips[0], "::1");
}

TEST(ExtractForwardedIpsTest, IPv6LoopbackBracketed)
{
   auto ips = extractForwardedIps("for=[::1]");
   ASSERT_EQ(ips.size(), 1u);
   EXPECT_EQ(ips[0], "::1");
}

TEST(ExtractForwardedIpsTest, IPv6WithPort)
{
   auto ips = extractForwardedIps("for=\"[2001:db8::1]:8787\"");
   ASSERT_EQ(ips.size(), 1u);
   EXPECT_EQ(ips[0], "2001:db8::1");
}

TEST(ExtractForwardedIpsTest, MultipleAddresses)
{
   auto ips = extractForwardedIps("for=192.168.1.1, for=\"[2001:db8::1]\"");
   ASSERT_EQ(ips.size(), 2u);
   EXPECT_EQ(ips[0], "192.168.1.1");
   EXPECT_EQ(ips[1], "2001:db8::1");
}

TEST(ExtractForwardedIpsTest, WithOtherDirectives)
{
   auto ips = extractForwardedIps("for=192.168.1.1;proto=https;host=example.com");
   ASSERT_EQ(ips.size(), 1u);
   EXPECT_EQ(ips[0], "192.168.1.1");
}

TEST(ExtractForwardedIpsTest, IPv4MappedIPv6)
{
   auto ips = extractForwardedIps("for=\"[::ffff:192.168.1.1]\"");
   ASSERT_EQ(ips.size(), 1u);
   EXPECT_EQ(ips[0], "::ffff:192.168.1.1");
}

TEST(ExtractForwardedIpsTest, NoForDirective)
{
   auto ips = extractForwardedIps("proto=https;host=example.com");
   EXPECT_TRUE(ips.empty());
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
