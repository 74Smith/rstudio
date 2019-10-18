/*
 * PluginMessageHandlerTests.cpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#include <shared_core/SafeConvert.hpp>

#include <launcher/plugins/PluginMessageHandler.hpp>
#include <tests/TestThat.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

void appendIntBytesToString(uint32_t val, std::string* pStr)
{
   pStr->append(reinterpret_cast<char*>(&val), PluginMessageHandler::MESSAGE_HEADER_SIZE);
}

test_context("PluginMessageHandlerTests")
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

      REQUIRE(messages.size() == 1);
      CHECK(messages.front() == "Hello, world!");
   }

   test_that("header bytes one-by-one are processed")
   {
      PluginMessageHandler handler;

      // construct message payload
      std::string message = "Hello, world!";
      uint32_t messageSize = boost::asio::detail::socket_ops::host_to_network_long(message.size());
      std::string payload;
      appendIntBytesToString(messageSize, &payload);
      payload += message;

      std::vector<std::string> messages;
      handler.handleBytes(payload.c_str(), 1, &messages);
      CHECK(messages.size() == 0);
      handler.handleBytes(payload.c_str() + 1, 1, &messages);
      CHECK(messages.size() == 0);
      handler.handleBytes(payload.c_str() + 2, 1, &messages);
      CHECK(messages.size() == 0);
      handler.handleBytes(payload.c_str() + 3, 1, &messages);
      CHECK(messages.size() == 0);
      handler.handleBytes(payload.c_str() + 4, 13, &messages);

      REQUIRE(messages.size() == 1);
      CHECK(messages.front() == "Hello, world!");
   }

   test_that("complex piecemeal message processed")
   {
      PluginMessageHandler handler;

      // construct message payload
      std::string messagePart1 = "Hello, world! ";
      std::string messagePart2 = "This is a little paragraph. ";
      std::string messagePart3 = "I hope you like it. ";
      std::string messagePart4 = "Also some unicode: ταБЬℓσ";
      std::string compundMessage = messagePart1 + messagePart2 + messagePart3 + messagePart4;
      size_t compoundSize = messagePart1.size() + messagePart2.size() +
                            messagePart3.size() + messagePart4.size();
      uint32_t messageSize = boost::asio::detail::socket_ops::host_to_network_long(compoundSize);

      std::string header;
      appendIntBytesToString(messageSize, &header);

      std::vector<std::string> messages;
      handler.handleBytes(header.c_str(), 2, &messages);
      CHECK(messages.size() == 0);
      handler.handleBytes(header.c_str() + 2, 2, &messages);
      CHECK(messages.size() == 0);
      handler.handleBytes(messagePart1.c_str(), messagePart1.size(), &messages);
      CHECK(messages.size() == 0);
      handler.handleBytes(messagePart2.c_str(), messagePart2.size(), &messages);
      CHECK(messages.size() == 0);
      handler.handleBytes(messagePart3.c_str(), messagePart3.size(), &messages);
      CHECK(messages.size() == 0);
      handler.handleBytes(messagePart4.c_str(), messagePart4.size(), &messages);

      REQUIRE(messages.size() == 1);
      CHECK(messages.front() == compundMessage);
   }

   test_that("multiple complex piecemeal messages combined into same buffer are processed")
   {
      PluginMessageHandler handler;

      // construct message payload
      std::string message1Part1 = "Hello, world! ";
      std::string message1Part2 = "This is a little paragraph. ";
      std::string message2Part1 = "I hope you like it. ";
      std::string message2Part2 = "Also some unicode: ταБЬℓσ" ;
      std::string message3Part1 = "This is the last and final message. ";
      std::string message3Part2 = "Isn't it great?";
      std::string compoundMessage1 = message1Part1 + message1Part2;
      std::string compoundMessage2 = message2Part1 + message2Part2;
      std::string compoundMessage3 = message3Part1 + message3Part2;
      size_t compoundSize1 = boost::asio::detail::socket_ops::host_to_network_long(message1Part1.size() +
                                                                                   message1Part2.size());
      size_t compoundSize2 = boost::asio::detail::socket_ops::host_to_network_long(message2Part1.size() +
                                                                                   message2Part2.size());
      size_t compoundSize3 = boost::asio::detail::socket_ops::host_to_network_long(message3Part1.size() +
                                                                                   message3Part2.size());

      std::string header1;
      std::string header2;
      std::string header3;
      appendIntBytesToString(compoundSize1, &header1);
      appendIntBytesToString(compoundSize2, &header2);
      appendIntBytesToString(compoundSize3, &header3);

      std::string compoundBuffer = header1 + compoundMessage1 + header2 + compoundMessage2 +
                                   header3 + compoundMessage3;
      std::vector<std::string> messages;

      size_t initialSize = PluginMessageHandler::MESSAGE_HEADER_SIZE + compoundMessage1.size() + PluginMessageHandler::MESSAGE_HEADER_SIZE + 10;
      size_t leftoverSize = compoundBuffer.size() - initialSize;

      handler.handleBytes(compoundBuffer.c_str(), initialSize, &messages);
      CHECK(messages.size() == 1);
      handler.handleBytes(compoundBuffer.c_str() + initialSize, leftoverSize, &messages);
      REQUIRE(messages.size() == 3);

      CHECK(messages.at(0) == compoundMessage1);
      CHECK(messages.at(1) == compoundMessage2);
      CHECK(messages.at(2) == compoundMessage3);
   }

   test_that("many message in same buffer test")
   {
      PluginMessageHandler handler;

      std::string compoundBuffer;
      for (int i = 0; i < 10; ++i)
      {
         std::string message = "This is message #" + core::safe_convert::numberToString(i);
         std::string header;
         appendIntBytesToString(boost::asio::detail::socket_ops::host_to_network_long(message.size()),
                                &header);
         compoundBuffer += (header + message);
      }

      size_t compoundSize = boost::asio::detail::socket_ops::host_to_network_long(compoundBuffer.size());
      std::vector<std::string> messages;

      handler.handleBytes(compoundBuffer.c_str(), compoundBuffer.size(), &messages);
      REQUIRE(messages.size() == 10);

      for (int i = 0; i < 10; ++i)
      {
         std::string message = "This is message #" + core::safe_convert::numberToString(i);
         CHECK(messages.at(i) == message);
      }
   }
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio
