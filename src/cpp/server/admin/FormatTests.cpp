/*
 * FormatTests.hpp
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

#include "include/admin/Format.hpp"
#include <gtest/gtest.h>

namespace rstudio {
namespace admin {
namespace utils {
namespace tests {

TEST(FormatTests, FormatSeconds)
{
   static constexpr int MIN = 60;
   static constexpr int HR = MIN * 60;
   static constexpr int DAY = HR * 24;

   std::string result = formatSeconds(1);
   EXPECT_EQ(result, "00:00:01");

   result = formatSeconds(MIN + 1);
   EXPECT_EQ(result, "00:01:01");

   result = formatSeconds(HR + MIN + 1);
   EXPECT_EQ(result, "01:01:01");

   result = formatSeconds(DAY + 1);
   EXPECT_EQ(result, "24:00:01");

   result = formatSeconds(100 * HR + 1);
   EXPECT_EQ(result, "100:00:01");

   result = formatSeconds(0.1);
   EXPECT_EQ(result, "00:00:00");
}

} // namespace tests
} // namespace utils
} // namespace admin
} // namespace rstudio

