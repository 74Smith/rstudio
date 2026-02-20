/*
 * NodeStatusTests.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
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
#include <server/load_balancer/Node.hpp>

namespace rstudio {
namespace server {
namespace load_balancer {

// --- codeToString ---

TEST(DbNodeStatusTest, CodeToStringReturnsExpectedLabels)
{
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::Offline), "Offline");
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::Starting), "Starting");
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::Deleting), "Deleting");
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::FailedToResolve), "Failed to resolve");
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::CookieInvalidHash), "Invalid secure cookie key");
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::CookieInvalidPermissions), "Invalid permissions on secure cookie key");
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::LauncherKeyInvalid), "Invalid launcher key");
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::LauncherKeyReadError), "Error reading launcher key");
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::InvalidLicense), "Invalid license");
   EXPECT_EQ(DbNodeStatus::codeToString(StatusCode::Online), "Online");
}

// --- stringToCode ---

TEST(DbNodeStatusTest, StringToCodeRoundTripsAllCodes)
{
   for (int i = 0; i < StatusCode::MaxStatusCode; ++i)
   {
      StatusCode code = static_cast<StatusCode>(i);
      std::string str = DbNodeStatus::codeToString(code);
      EXPECT_EQ(DbNodeStatus::stringToCode(str), code) << "Round-trip failed for: " << str;
   }
}

TEST(DbNodeStatusTest, StringToCodeIsCaseInsensitive)
{
   EXPECT_EQ(DbNodeStatus::stringToCode("ONLINE"), StatusCode::Online);
   EXPECT_EQ(DbNodeStatus::stringToCode("online"), StatusCode::Online);
   EXPECT_EQ(DbNodeStatus::stringToCode("Online"), StatusCode::Online);
   EXPECT_EQ(DbNodeStatus::stringToCode("STARTING"), StatusCode::Starting);
}

TEST(DbNodeStatusTest, StringToCodeReturnsOfflineForUnknown)
{
   EXPECT_EQ(DbNodeStatus::stringToCode(""), StatusCode::Offline);
   EXPECT_EQ(DbNodeStatus::stringToCode("garbage"), StatusCode::Offline);
}

// --- Constructors ---

TEST(DbNodeStatusTest, DefaultConstructorIsOffline)
{
   DbNodeStatus status;
   EXPECT_EQ(status.code, StatusCode::Offline);
   EXPECT_TRUE(status.message.empty());
}

TEST(DbNodeStatusTest, CodeOnlyConstructor)
{
   DbNodeStatus status(StatusCode::Online);
   EXPECT_EQ(status.code, StatusCode::Online);
   EXPECT_TRUE(status.message.empty());
}

TEST(DbNodeStatusTest, CodeAndMessageConstructor)
{
   DbNodeStatus status(StatusCode::Offline, "version mismatch");
   EXPECT_EQ(status.code, StatusCode::Offline);
   EXPECT_EQ(status.message, "version mismatch");
}

// --- Comparison operators ---

TEST(DbNodeStatusTest, EqualityComparesCodeOnly)
{
   DbNodeStatus status(StatusCode::Online, "some message");
   EXPECT_TRUE(status == StatusCode::Online);
   EXPECT_FALSE(status == StatusCode::Offline);
}

TEST(DbNodeStatusTest, InequalityComparesCodeOnly)
{
   DbNodeStatus status(StatusCode::Online);
   EXPECT_TRUE(status != StatusCode::Offline);
   EXPECT_FALSE(status != StatusCode::Online);
}

// --- toString (display format) ---

TEST(DbNodeStatusTest, ToStringWithoutMessage)
{
   DbNodeStatus status(StatusCode::Online);
   EXPECT_EQ(status.toString(), "Online");
}

TEST(DbNodeStatusTest, ToStringWithMessage)
{
   DbNodeStatus status(StatusCode::Offline, "Positron version mismatch, expected 2026.02.0-100, found 2026.01.0-50");
   EXPECT_EQ(status.toString(), "Offline (Positron version mismatch, expected 2026.02.0-100, found 2026.01.0-50)");
}

// --- serialize / deserialize ---

TEST(DbNodeStatusTest, SerializeWithoutMessage)
{
   DbNodeStatus status(StatusCode::Starting);
   EXPECT_EQ(status.serialize(), "Starting");
}

TEST(DbNodeStatusTest, SerializeWithMessage)
{
   DbNodeStatus status(StatusCode::Offline, "some detail");
   EXPECT_EQ(status.serialize(), "Offline|some detail");
}

TEST(DbNodeStatusTest, DeserializeWithoutMessage)
{
   DbNodeStatus status = DbNodeStatus::deserialize("Online");
   EXPECT_EQ(status.code, StatusCode::Online);
   EXPECT_TRUE(status.message.empty());
}

TEST(DbNodeStatusTest, DeserializeWithMessage)
{
   DbNodeStatus status = DbNodeStatus::deserialize("Offline|version mismatch");
   EXPECT_EQ(status.code, StatusCode::Offline);
   EXPECT_EQ(status.message, "version mismatch");
}

TEST(DbNodeStatusTest, DeserializePreservesPipeInMessage)
{
   DbNodeStatus status = DbNodeStatus::deserialize("Offline|msg with | pipe");
   EXPECT_EQ(status.code, StatusCode::Offline);
   EXPECT_EQ(status.message, "msg with | pipe");
}

TEST(DbNodeStatusTest, SerializeDeserializeRoundTrip)
{
   DbNodeStatus original(StatusCode::Offline, "Positron version mismatch, expected 2026.02.0-100, found 2026.01.0-50");
   DbNodeStatus restored = DbNodeStatus::deserialize(original.serialize());

   EXPECT_EQ(restored.code, original.code);
   EXPECT_EQ(restored.message, original.message);
}

TEST(DbNodeStatusTest, SerializeDeserializeRoundTripAllCodesNoMessage)
{
   for (int i = 0; i < StatusCode::MaxStatusCode; ++i)
   {
      StatusCode code = static_cast<StatusCode>(i);
      DbNodeStatus original(code);
      DbNodeStatus restored = DbNodeStatus::deserialize(original.serialize());
      EXPECT_EQ(restored.code, code) << "Round-trip failed for code: " << DbNodeStatus::codeToString(code);
      EXPECT_TRUE(restored.message.empty());
   }
}

TEST(DbNodeStatusTest, DeserializeUnknownCodeDefaultsToOffline)
{
   DbNodeStatus status = DbNodeStatus::deserialize("UnknownStatus|with a message");
   EXPECT_EQ(status.code, StatusCode::Offline);
   EXPECT_EQ(status.message, "with a message");
}

} // namespace load_balancer
} // namespace server
} // namespace rstudio
