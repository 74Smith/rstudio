/*
 * PluginMessageHandler.hpp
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

#ifndef LAUNCHER_PLUGINS_PLUGIN_MESSAGE_HANDLER_HPP
#define LAUNCHER_PLUGINS_PLUGIN_MESSAGE_HANDLER_HPP

#include <string>
#include <vector>

#include <boost/noncopyable.hpp>

#include <shared_core/Error.hpp>

// max message size define
// used to prevent buffer resizing
// and to protect against reading garbage messages
#define DEFAULT_MAX_MESSAGE_SIZE 5242880 // 5 MiB

namespace rstudio {
namespace job_launcher {
namespace plugins {

// manages message parsing state for output received from a plugin
class PluginMessageHandler : boost::noncopyable
{
public:
   PluginMessageHandler();
   PluginMessageHandler(uint32_t maxMessageSize);

   virtual ~PluginMessageHandler();

   core::Error handleBytes(const char* bufferPtr, size_t len,
                           std::vector<std::string>* pOutMessages);

   // formats the given input message into the full bytes to be sent over the wire
   static std::string formatMessage(const std::string& message);

   // we use a 4-byte message header to indicate how large the message is
   static const unsigned short MESSAGE_HEADER_SIZE = 4;

private:
   uint32_t MAX_MESSAGE_SIZE;

   // total amount of bytes to read for this message (excluding 4-byte header)
   uint32_t bytesToRead_;

   // total amount of bytes read for this message (including 4-byte header)
   uint32_t bytesRead_;

   // buffer for incoming messages
   char* messageBuffer_;

   int appendHeaderBytes(const char* buff, size_t maxSize);

};

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_PLUGINS_PLUGIN_MESSAGE_HANDLER_HPP

