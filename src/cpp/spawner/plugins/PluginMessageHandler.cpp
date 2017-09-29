/*
 * PluginMessageHandler.cpp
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
#include <boost/system/error_code.hpp>

#include <core/SafeConvert.hpp>
#include <spawner/plugins/PluginMessageHandler.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

using namespace rstudio::core;

int PluginMessageHandler::appendHeaderBytes(const char* buff, size_t offset, size_t maxSize)
{
   int numAppended = 0;

   for (int i = offset; i < 4; ++i)
   {
      bytesToRead_  = *reinterpret_cast<const uint32_t*>(buff);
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

      if (bytesRead_ < 4)
      {
         bytesProcessed = appendHeaderBytes(bufferPtr, bytesRead_, len);
         bytesRead_ += bytesProcessed;

         if (bytesRead_ == 4)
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
      moreMessages = bytesProcessed + bytesToRead_ < len;
      size_t bytesToCopy = moreMessages ? bytesToRead_ : len - bytesProcessed;
      const char* messageStart = bufferPtr + bytesProcessed;
      std::memcpy(&messageBuffer_[bytesRead_], messageStart, bytesToCopy);
      bytesRead_ += bytesToCopy;
      bytesProcessed += bytesToCopy;

      // check to see if we have formed a full message
      if (bytesRead_ == bytesToRead_ + 4)
      {
         // emit a buffer object that delineates the correct region in the passed in buffer
         // where the actual message bytes are
         pOutMessages->emplace_back(messageStart, bytesToRead_);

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
} // namespace spawner
} // namespace rstudio
