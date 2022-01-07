/*
 * CryptoTests.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant to the terms of a commercial license agreement
 * with RStudio, then this program is licensed to you under the following terms:
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
 * documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
 * WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

#include <tests/TestThat.hpp>

#include <shared_core/system/Crypto.hpp>

namespace rstudio {
namespace core {
namespace system {
namespace crypto {

TEST_CASE("Crypto Tests")
{
   SECTION("Detect embedded encryption key hash")
   {
      // valid
      CHECK(passwordContainsKeyHash("1234ABCDtheencryptedpassword1234ABCD"));

      // prefix and suffix don't match
      CHECK_FALSE(passwordContainsKeyHash("1234ABCDtheencryptedpassword5678ABCD"));

      // nothing but key...
      CHECK_FALSE(passwordContainsKeyHash("1234ABCD1234ABCD"));

      // plain text
      CHECK_FALSE(passwordContainsKeyHash("MyPlainTextPassword!!"));
   }

   SECTION("Parse embedded encryption key hash")
   {
      auto result = splitPasswordKeyHash("1234ABCDtheencryptedpassword1234ABCD");
      CHECK(result.first == "1234ABCD");
      CHECK(result.second == "theencryptedpassword");
   }

   SECTION("Parse password without embedded key hash")
   {
      auto result = splitPasswordKeyHash("MyPlainTextPassword!!");
      CHECK(result.first.empty());
      CHECK(result.second == "MyPlainTextPassword!!");
   }
}

} // namespace crypto
} // namespace system
} // namespace core
} // namespace rstudio
