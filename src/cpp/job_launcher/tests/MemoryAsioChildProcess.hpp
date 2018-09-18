/*
 * MemoryAsioChildProcess.cpp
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

#ifndef LAUNCHER_TESTS_MEMORY_ASIO_CHILD_PROCESS_HPP
#define LAUNCHER_TESTS_MEMORY_ASIO_CHILD_PROCESS_HPP

#include <core/system/PosixChildProcess.hpp>
#include <core/system/PosixProcess.hpp>

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace plugins {

struct MemoryAsioChildProcess : public core::system::IAsioAsyncChildProcess
{
   MemoryAsioChildProcess(boost::asio::io_service& ioservice,
                          boost::function<void(const std::string& input)> func =
                             boost::function<void(const std::string& input)>()) :
      ioService(ioservice), onInput(func), hasExited(false)
   {
   }

   Error run(const core::system::ProcessCallbacks& cb)
   {
      callbacks = cb;
      return Success();
   }

   void asyncWriteToStdin(const std::string& input, bool eof)
   {
      receivedMessages.push_back(input);
      if (onInput)
         onInput(input);
   }

   bool exited()
   {
      return hasExited;
   }

   Error terminate()
   {
      hasExited = true;
      if (callbacks.onExit)
         callbacks.onExit(0);
      return Success();
   }

   void writeStdout(const std::string& input)
   {
      // call callback
      // note we are sending nullptr for ProcessOperations
      // since we do not derive from it (unncessary)
      if (callbacks.onStdout)
      {
         ioService.post(
         [this, input]
         {
            callbacks.onStdout(*static_cast<core::system::ProcessOperations*>(nullptr), input);
         });
      }
   }

   boost::asio::io_service& ioService;
   boost::function<void(const std::string& input)> onInput;
   bool hasExited;
   core::system::ProcessCallbacks callbacks;
   std::vector<std::string> receivedMessages;
};

}
}
}

#endif // LAUNCHER_TESTS_MEMORY_ASIO_CHILD_PROCESS_HPP
