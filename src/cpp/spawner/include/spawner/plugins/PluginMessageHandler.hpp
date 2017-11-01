/*
 * PluginMessageHandler.hpp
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

#ifndef SPAWNER_PLUGINS_PLUGIN_MESSAGE_HANDLER_HPP
#define SPAWNER_PLUGINS_PLUGIN_MESSAGE_HANDLER_HPP

#include <string>
#include <vector>

#include <boost/noncopyable.hpp>

#include <core/Error.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

// manages message parsing state for output received from a plugin
class PluginMessageHandler : boost::noncopyable
{
public:
   // initializes the plugin manager with the io_service that should be used to post work
   // and information about the clusters (plugins) it should manage
   PluginMessageHandler();
   virtual ~PluginMessageHandler();

   core::Error handleBytes(const char* bufferPtr, size_t len,
                           std::vector<std::string>* pOutMessages);

   // formats the given input message into the full bytes to be sent over the wire
   static std::string formatMessage(const std::string& message);

   // max message size define
   // we set this explicitly to prevent buffer resizing
   // and to protect against reading garbage messages
   static const uint32_t MAX_MESSAGE_SIZE = 524288; // 512KB

   // we use a 4-byte message header to indicate how large the message is
   static const unsigned short MESSAGE_HEADER_SIZE = 4;

private:
   // total amount of bytes to read for this message (excluding 4-byte header)
   uint32_t bytesToRead_;

   // total amount of bytes read for this message (including 4-byte header)
   uint32_t bytesRead_;

   // buffer for incoming messages
   char* messageBuffer_;

   int appendHeaderBytes(const char* buff, size_t maxSize);

};

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_PLUGINS_PLUGIN_MESSAGE_HANDLER_HPP

