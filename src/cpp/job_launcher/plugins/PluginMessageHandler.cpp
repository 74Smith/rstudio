/*
 * PluginMessageHandler.cpp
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

#include <launcher/plugins/PluginMessageHandler.hpp>

#include <algorithm>

#include <boost/asio.hpp>
#include <boost/system/error_code.hpp>

#include <shared_core/SafeConvert.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

using namespace rstudio::core;

PluginMessageHandler::PluginMessageHandler() :
   MAX_MESSAGE_SIZE(DEFAULT_MAX_MESSAGE_SIZE), bytesToRead_(0), bytesRead_(0)
{
   messageBuffer_ = new char[MAX_MESSAGE_SIZE];
}

PluginMessageHandler::PluginMessageHandler(uint32_t maxMessageSize) :
   MAX_MESSAGE_SIZE(maxMessageSize), bytesToRead_(0), bytesRead_(0)
{
   messageBuffer_ = new char[MAX_MESSAGE_SIZE];
}

PluginMessageHandler::~PluginMessageHandler()
{
   delete[] messageBuffer_;
}

std::string PluginMessageHandler::formatMessage(const std::string &message)
{
   size_t size = boost::asio::detail::socket_ops::host_to_network_long(message.size());

   // write header and message to one buffer
   std::string payload;
   payload.append(reinterpret_cast<char*>(&size), MESSAGE_HEADER_SIZE);
   payload += message;

   return payload;
}

int PluginMessageHandler::appendHeaderBytes(const char* buff, size_t maxSize)
{
   // clamp max size at maximum size of header
   maxSize = maxSize > (MESSAGE_HEADER_SIZE - bytesRead_) ? (MESSAGE_HEADER_SIZE - bytesRead_) : maxSize;

   // append bytes to the header
   int numAppended = 0;
   for (size_t i = 0; i < maxSize; ++i)
   {
      // static cast to unsigned char to ensure that the message size calculation works correctly
      bytesToRead_ |= static_cast<unsigned char>(buff[i]) << ((i + bytesRead_) * 8);
      ++numAppended;
   }

   return numAppended;
}

Error PluginMessageHandler::handleBytes(const char* bufferPtr, size_t len,
                                        std::vector<std::string>* pOutMessages)
{
   bool moreMessages = false;

   do
   {
      // keeps track of how many buffer bytes we have processed
      size_t bytesProcessed = 0;

      if (bytesRead_ < MESSAGE_HEADER_SIZE)
      {
         bytesProcessed = appendHeaderBytes(bufferPtr, len);
         bytesRead_ += bytesProcessed;

         if (bytesRead_ == MESSAGE_HEADER_SIZE)
         {
            // the header has been fully read now
            // ensure the format of the header is in correct machine endianness
            bytesToRead_ = boost::asio::detail::socket_ops::network_to_host_long(bytesToRead_);

            // if the specified message size is greater than max, signal an error
            if (bytesToRead_ > MAX_MESSAGE_SIZE)
            {
               Error sizeError = systemError(boost::system::errc::protocol_error,
                                             "Received message with size " +
                                             safe_convert::numberToString<uint32_t>(bytesToRead_) +
                                             " which is greater than maximum allowed message size " +
                                             safe_convert::numberToString<uint32_t>(MAX_MESSAGE_SIZE),
                                             ERROR_LOCATION);
               return sizeError;
            }
         }
         else
         {
            // we're not finished building the header, so just return
            return Success();
         }
      }

      // read message bytes into buffer
      size_t bytesLeftToRead = bytesToRead_ - bytesRead_ + MESSAGE_HEADER_SIZE;
      moreMessages = bytesLeftToRead <= (len - bytesProcessed);
      size_t bytesToCopy = std::min(bytesLeftToRead, (len - bytesProcessed));
      const char* messageStart = bufferPtr + bytesProcessed;
      std::memcpy(messageBuffer_ + (bytesRead_ - MESSAGE_HEADER_SIZE), messageStart, bytesToCopy);
      bytesRead_ += bytesToCopy;
      bytesProcessed += bytesToCopy;

      // check to see if we have formed a full message
      if (bytesRead_ == bytesToRead_ + MESSAGE_HEADER_SIZE)
      {
         // emit a buffer object that delineates the correct region in the passed in buffer
         // where the actual message bytes are
         pOutMessages->emplace_back(messageBuffer_, bytesToRead_);

         // reset tracking variables
         bytesRead_ = 0;
         bytesToRead_ = 0;

         // keep parsing while we have more messages in this buffer
         if (moreMessages)
         {
            bufferPtr += bytesProcessed;
            len -= bytesProcessed;
         }
         else
            return Success();
      }
      else
         return Success();
   } while (moreMessages);

   return Success();
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio
