/*
 * PluginMessageHandlerTests.cpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#include <boost/asio.hpp>
#include <boost/filesystem.hpp>

#include <spawner/plugins/PluginMessageHandler.hpp>
#include <tests/TestThat.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

void appendIntBytesToString(uint32_t val, std::string* pStr)
{
   pStr->append(reinterpret_cast<char*>(&val), 4);
}

context("PluginMessageHandlerTests")
{
   test_that("simple message is processed")
   {
      PluginMessageHandler handler;

      // construct message payload
      std::string message = "Hello, world!";
      uint32_t messageSize = boost::asio::detail::socket_ops::host_to_network_long(message.size());
      std::string payload;
      appendIntBytesToString(messageSize, &payload);
      payload += message;

      std::vector<std::string> messages;
      handler.handleBytes(payload.c_str(), payload.size(), &messages);

      CHECK(messages.size() == 1);
      CHECK(messages.front() == "Hello, world!");
   }
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
