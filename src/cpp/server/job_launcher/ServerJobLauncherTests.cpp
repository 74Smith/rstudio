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

} // namespace job_launcher
} // namespace server
} // namespace rstudio
