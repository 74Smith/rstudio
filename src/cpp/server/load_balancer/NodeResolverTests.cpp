/*
 * NodeResolverTests.cpp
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
#include <boost/system/error_code.hpp>
#include <server/load_balancer/Node.hpp>
#include "NodeResolver.hpp"

namespace rstudio {
namespace server {
namespace load_balancer {

// ---------------------------------------------------------------------------
// Node(string) constructor parsing tests
// ---------------------------------------------------------------------------

TEST(NodeParsingTest, IPv6BracketedAddressOnly)
{
   Node node("[::1]");
   EXPECT_EQ(node.host, "::1");
   EXPECT_EQ(node.port, "");
}

TEST(NodeParsingTest, IPv6BracketedAddressWithPort)
{
   Node node("[::1]:8787");
   EXPECT_EQ(node.host, "::1");
   EXPECT_EQ(node.port, "8787");
}

TEST(NodeParsingTest, IPv6FullAddressOnly)
{
   Node node("[2001:db8::1]");
   EXPECT_EQ(node.host, "2001:db8::1");
   EXPECT_EQ(node.port, "");
}

TEST(NodeParsingTest, IPv6FullAddressWithPort)
{
   Node node("[2001:db8::1]:443");
   EXPECT_EQ(node.host, "2001:db8::1");
   EXPECT_EQ(node.port, "443");
}

TEST(NodeParsingTest, IPv6LongAddressWithPort)
{
   Node node("[fe80::1ff:fe23:4567:890a]:8080");
   EXPECT_EQ(node.host, "fe80::1ff:fe23:4567:890a");
   EXPECT_EQ(node.port, "8080");
}

TEST(NodeParsingTest, IPv6MissingClosingBracket)
{
   Node node("[::1");
   EXPECT_EQ(node.host, "[::1");
   EXPECT_EQ(node.port, "");
}

TEST(NodeParsingTest, IPv4Address)
{
   Node node("192.168.1.1:8787");
   EXPECT_EQ(node.host, "192.168.1.1");
   EXPECT_EQ(node.port, "8787");
}

TEST(NodeParsingTest, IPv4AddressNoPort)
{
   Node node("192.168.1.1");
   EXPECT_EQ(node.host, "192.168.1.1");
   EXPECT_EQ(node.port, "");
}

TEST(NodeParsingTest, HostnameWithPort)
{
   Node node("server1.example.com:8787");
   EXPECT_EQ(node.host, "server1.example.com");
   EXPECT_EQ(node.port, "8787");
}

TEST(NodeParsingTest, HostnameOnly)
{
   Node node("server1.example.com");
   EXPECT_EQ(node.host, "server1.example.com");
   EXPECT_EQ(node.port, "");
}

TEST(NodeParsingTest, EmptyString)
{
   Node node("");
   EXPECT_EQ(node.host, "");
   EXPECT_EQ(node.port, "");
}

TEST(NodeParsingTest, IPv6EmptyBrackets)
{
   Node node("[]");
   EXPECT_EQ(node.host, "");
   EXPECT_EQ(node.port, "");
}

TEST(NodeParsingTest, IPv6EmptyBracketsWithPort)
{
   Node node("[]:8787");
   EXPECT_EQ(node.host, "");
   EXPECT_EQ(node.port, "8787");
}

TEST(NodeParsingTest, IPv6BracketedNoPortColon)
{
   // Bracket followed by something other than ':'
   Node node("[::1]garbage");
   EXPECT_EQ(node.host, "::1");
   EXPECT_EQ(node.port, "");
}

TEST(NodeParsingTest, IPv6BracketedEmptyPort)
{
   Node node("[::1]:");
   EXPECT_EQ(node.host, "::1");
   EXPECT_EQ(node.port, "");
}

// ---------------------------------------------------------------------------
// getNextId() tests
// ---------------------------------------------------------------------------

TEST(GetNextIdTest, EmptyVector)
{
   std::vector<Node> nodes;
   EXPECT_EQ(getNextId(nodes), 1);
}

TEST(GetNextIdTest, SingleNode)
{
   std::vector<Node> nodes;
   Node n;
   n.id = "1";
   nodes.push_back(n);
   EXPECT_EQ(getNextId(nodes), 2);
}

TEST(GetNextIdTest, MultipleNodesReturnsMaxPlusOne)
{
   std::vector<Node> nodes;
   Node n1; n1.id = "3";
   Node n2; n2.id = "7";
   Node n3; n3.id = "5";
   nodes.push_back(n1);
   nodes.push_back(n2);
   nodes.push_back(n3);
   EXPECT_EQ(getNextId(nodes), 8);
}

TEST(GetNextIdTest, NonNumericIdFallsBackToOne)
{
   std::vector<Node> nodes;
   Node n;
   n.id = "not-a-number";
   nodes.push_back(n);
   EXPECT_EQ(getNextId(nodes), 1);
}

TEST(GetNextIdTest, GapInIds)
{
   std::vector<Node> nodes;
   Node n1; n1.id = "1";
   Node n2; n2.id = "10";
   nodes.push_back(n1);
   nodes.push_back(n2);
   EXPECT_EQ(getNextId(nodes), 11);
}

// ---------------------------------------------------------------------------
// resolveNodeLastSeen() tests
// ---------------------------------------------------------------------------

TEST(ResolveNodeLastSeenTest, SetsLastSeen)
{
   Node node;
   EXPECT_TRUE(node.lastSeen.empty());
   resolveNodeLastSeen(&node);
   EXPECT_FALSE(node.lastSeen.empty());
}

TEST(ResolveNodeLastSeenTest, UpdatesExistingLastSeen)
{
   Node node;
   node.lastSeen = "2020-01-01T00:00:00.000000Z";
   resolveNodeLastSeen(&node);
   EXPECT_NE(node.lastSeen, "2020-01-01T00:00:00.000000Z");
}

// ---------------------------------------------------------------------------
// Node equality / comparison operator tests
// ---------------------------------------------------------------------------

TEST(NodeEqualityTest, SameHostAndPort)
{
   Node a("server1:8787");
   Node b("server1:8787");
   EXPECT_EQ(a, b);
}

TEST(NodeEqualityTest, DifferentPort)
{
   Node a("server1:8787");
   Node b("server1:443");
   EXPECT_NE(a, b);
}

TEST(NodeEqualityTest, DifferentHost)
{
   Node a("server1:8787");
   Node b("server2:8787");
   EXPECT_NE(a, b);
}

TEST(NodeEqualityTest, MatchesByIpv4WhenBothResolved)
{
   Node a;
   a.host = "server1.example.com";
   a.ip = "10.0.0.1";
   a.port = "8787";

   Node b;
   b.host = "server1-alias.example.com";
   b.ip = "10.0.0.1";
   b.port = "8787";

   EXPECT_EQ(a, b);
}

TEST(NodeEqualityTest, FallsBackToHostWhenIpv4Missing)
{
   Node a;
   a.host = "server1";
   a.port = "8787";

   Node b;
   b.host = "server1";
   b.ip = "10.0.0.1";
   b.port = "8787";

   EXPECT_EQ(a, b);
}

TEST(NodeLessThanTest, OrdersByHost)
{
   Node a("aaa:8787");
   Node b("bbb:8787");
   EXPECT_LT(a, b);
}

TEST(NodeLessThanTest, OrdersByPortWhenHostEqual)
{
   Node a("server1:443");
   Node b("server1:8787");
   EXPECT_LT(a, b);
}

// ---------------------------------------------------------------------------
// resolveIp() tests
// ---------------------------------------------------------------------------

TEST(ResolveIpTest, IPv4HostnameResolution)
{
   Node node;
   node.host = "localhost";
   node.port = "8787";
   // localhost typically resolves to 127.0.0.1 (loopback), which resolveIp
   // filters out — so we expect an error here, confirming the function ran
   // the resolver and applied filtering.
   Error error = resolveIp(&node, "test: hostname resolution");
   // loopback is filtered, so this should fail
   EXPECT_TRUE(error);
   EXPECT_EQ(node.dbStatus, DbNodeStatus::FailedToResolve);
}

TEST(ResolveIpTest, IPv6LoopbackResolution)
{
   Node node;
   node.host = "::1";
   node.port = "8787";
   // ::1 is IPv6 loopback. With the default IPv4 setting, the resolver
   // itself will fail on an IPv6 address. Either way (resolver error or
   // loopback filter), we expect an error and FailedToResolve status.
   Error error = resolveIp(&node, "test: ipv6 loopback resolution");
   EXPECT_TRUE(error);
   EXPECT_EQ(node.dbStatus, DbNodeStatus::FailedToResolve);
}

TEST(ResolveIpTest, UnresolvableHost)
{
   Node node;
   node.host = "this-host-definitely-does-not-exist.invalid";
   node.port = "8787";
   Error error = resolveIp(&node, "test: unresolvable host");
   EXPECT_TRUE(error);
   EXPECT_EQ(node.dbStatus, DbNodeStatus::FailedToResolve);
}

TEST(ResolveIpTest, LoopbackFilteredOut)
{
   Node node;
   node.host = "127.0.0.1";
   node.port = "8787";
   Error error = resolveIp(&node, "test: loopback filtered");
   // 127.0.0.1 resolves to itself (loopback) and should be filtered out
   EXPECT_TRUE(error);
   EXPECT_EQ(node.dbStatus, DbNodeStatus::FailedToResolve);
}

TEST(ResolveIpTest, NonLoopbackIpv4Resolves)
{
   Node node;
   node.host = "10.0.0.1";
   node.port = "8787";
   Error error = resolveIp(&node, "test: non-loopback IPv4");
   EXPECT_FALSE(error);
   EXPECT_EQ(node.ip, "10.0.0.1");
}

TEST(ResolveIpTest, MulticastFilteredOut)
{
   Node node;
   node.host = "224.0.0.1";
   node.port = "8787";
   Error error = resolveIp(&node, "test: multicast filtered");
   EXPECT_TRUE(error);
   EXPECT_EQ(node.dbStatus, DbNodeStatus::FailedToResolve);
}

TEST(ResolveIpTest, ResolveSetsIpPreservesHost)
{
   Node node;
   node.host = "10.0.0.1";
   node.port = "8787";
   Error error = resolveIp(&node, "test: preserves host");
   EXPECT_FALSE(error);
   EXPECT_EQ(node.ip, "10.0.0.1");
   EXPECT_EQ(node.host, "10.0.0.1");
}

TEST(ResolveIpTest, SuccessDoesNotSetFailedStatus)
{
   Node node;
   node.host = "10.0.0.1";
   node.port = "8787";
   node.dbStatus = DbNodeStatus::Starting;
   Error error = resolveIp(&node, "test: status preserved on success");
   EXPECT_FALSE(error);
   EXPECT_EQ(node.dbStatus, DbNodeStatus::Starting);
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
