/*
 * ServerJobLauncherTests.cpp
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

#include "../ServerJobLauncher.hpp"

namespace rstudio {
namespace server {
namespace job_launcher {

TEST(IsLocalAddressTest, Localhost)
{
   EXPECT_TRUE(isLocalAddress("localhost"));
}

TEST(IsLocalAddressTest, IPv4Loopback)
{
   EXPECT_TRUE(isLocalAddress("127.0.0.1"));
}

TEST(IsLocalAddressTest, IPv6Loopback)
{
   EXPECT_TRUE(isLocalAddress("::1"));
}

TEST(IsLocalAddressTest, RemoteAddress)
{
   EXPECT_FALSE(isLocalAddress("10.0.0.5"));
}

TEST(IsLocalAddressTest, EmptyString)
{
   EXPECT_FALSE(isLocalAddress(""));
}

TEST(IsLocalAddressTest, RemoteHostname)
{
   EXPECT_FALSE(isLocalAddress("launcher.example.com"));
}

// Tests for formatCallbackAddress, which normalizes the
// launcher-sessions-callback-address config value into a full URL.
// Typical documented input: "http://localhost:8787"

TEST(FormatCallbackAddressTest, FullUrlPassedThrough)
{
   EXPECT_EQ("http://localhost:8787",
      formatCallbackAddress("http://localhost:8787", false, "8787"));
}

TEST(FormatCallbackAddressTest, HttpsUrlPassedThrough)
{
   EXPECT_EQ("https://server.example.com:443",
      formatCallbackAddress("https://server.example.com:443", true, "443"));
}

TEST(FormatCallbackAddressTest, FullUrlWithPathPreservesPath)
{
   EXPECT_EQ("http://server.example.com:8787/rpc",
      formatCallbackAddress("http://server.example.com:8787/rpc", false, "8787"));
}

TEST(FormatCallbackAddressTest, IPv4FullUrlPreserved)
{
   EXPECT_EQ("http://192.168.1.1:8787",
      formatCallbackAddress("http://192.168.1.1:8787", false, "8787"));
}

TEST(FormatCallbackAddressTest, BracketedIPv6FullUrlPreserved)
{
   EXPECT_EQ("https://[::1]:8787",
      formatCallbackAddress("https://[::1]:8787", true, "8787"));
}

TEST(FormatCallbackAddressTest, BracketedIPv6WithPathPreserved)
{
   EXPECT_EQ("https://[2001:db8::1]:9443/rpc",
      formatCallbackAddress("https://[2001:db8::1]:9443/rpc", true, "9443"));
}

// Bare hostnames (no scheme) get scheme prepended and port appended
TEST(FormatCallbackAddressTest, BareHostnameGetsSchemeAndPort)
{
   EXPECT_EQ("http://myserver:8787",
      formatCallbackAddress("myserver", false, "8787"));
}

TEST(FormatCallbackAddressTest, BareHostnameSslGetsHttps)
{
   EXPECT_EQ("https://myserver:443",
      formatCallbackAddress("myserver", true, "443"));
}

TEST(FormatCallbackAddressTest, BareIPv4GetsSchemeAndPort)
{
   EXPECT_EQ("http://192.168.1.1:8787",
      formatCallbackAddress("192.168.1.1", false, "8787"));
}

// Bare IPv6 addresses get brackets, scheme, and port
TEST(FormatCallbackAddressTest, BareIPv6LoopbackGetsBracketed)
{
   EXPECT_EQ("http://[::1]:8787",
      formatCallbackAddress("::1", false, "8787"));
}

TEST(FormatCallbackAddressTest, BareIPv6FullAddressGetsBracketed)
{
   EXPECT_EQ("https://[2001:db8::1]:443",
      formatCallbackAddress("2001:db8::1", true, "443"));
}

TEST(FormatCallbackAddressTest, BareIPv4MappedIPv6GetsBracketed)
{
   EXPECT_EQ("http://[::ffff:192.168.1.1]:8787",
      formatCallbackAddress("::ffff:192.168.1.1", false, "8787"));
}

// Already-bracketed bare IPv6 (no scheme) gets scheme and port
TEST(FormatCallbackAddressTest, BracketedIPv6NoSchemeGetsSchemeAndPort)
{
   EXPECT_EQ("http://[::1]:8787",
      formatCallbackAddress("[::1]", false, "8787"));
}

// URL with scheme but no port gets port appended
TEST(FormatCallbackAddressTest, UrlWithoutPortGetsPortAppended)
{
   EXPECT_EQ("http://myserver:8787",
      formatCallbackAddress("http://myserver", false, "8787"));
}

TEST(FormatCallbackAddressTest, BracketedIPv6UrlWithoutPortGetsPortAppended)
{
   EXPECT_EQ("https://[::1]:443",
      formatCallbackAddress("https://[::1]", true, "443"));
}

// Proxy scenario: URL with scheme + path but no port is preserved as-is.
// Admins behind a reverse proxy set addresses like
// https://10.12.250.213/rstudio and intentionally omit the port.
// https://github.com/rstudio/rstudio-pro/pull/10159
TEST(FormatCallbackAddressTest, UrlWithPathButNoPortPreserved)
{
   EXPECT_EQ("https://10.12.250.213/rstudio",
      formatCallbackAddress("https://10.12.250.213/rstudio", true, "443"));
}

TEST(FormatCallbackAddressTest, HttpUrlWithPathButNoPortPreserved)
{
   EXPECT_EQ("http://server.example.com/rstudio",
      formatCallbackAddress("http://server.example.com/rstudio", false, "8787"));
}

TEST(FormatCallbackAddressTest, BracketedIPv6UrlWithPathButNoPortPreserved)
{
   EXPECT_EQ("https://[2001:db8::1]/rpc",
      formatCallbackAddress("https://[2001:db8::1]/rpc", true, "443"));
}

// Bare hostname with path (no scheme) gets scheme prepended and port
// inserted before the path, not appended at the end.
TEST(FormatCallbackAddressTest, BareHostnameWithPathGetsPortBeforePath)
{
   EXPECT_EQ("http://myserver:8787/rstudio",
      formatCallbackAddress("myserver/rstudio", false, "8787"));
}

TEST(FormatCallbackAddressTest, BareIPv4WithPathGetsPortBeforePath)
{
   EXPECT_EQ("http://192.168.1.1:8787/rstudio",
      formatCallbackAddress("192.168.1.1/rstudio", false, "8787"));
}

} // namespace job_launcher
} // namespace server
} // namespace rstudio
