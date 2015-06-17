/*
 * FilebaseHost.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/system/System.hpp>
#include <core/system/Process.hpp>

#include <session/SessionModuleContext.hpp>
#include <session/SessionOptionsOverlay.hpp>

#include "FilebaseHost.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace session {  
namespace modules {
namespace collab {

FilebaseHost::FilebaseHost() :
   initialized_(false)
{
}

core::Error FilebaseHost::start(
                          const std::string& sentryPath,
                          const std::string& initialDataPath,
                          core::system::ProcessSupervisor& supervisor,
                          boost::function<void(int)> onStarted,
                          boost::function<void(core::Error)> onError,
                          boost::function<void()> onCompleted)
{
   // ensure the executable exists
   FilePath filebasePath(session::options().getOverlayOption(kFilebasePath));
   if (!filebasePath.exists())
   {
      return pathNotFoundError(filebasePath.absolutePath(),
                               ERROR_LOCATION);
   }

   // save callbacks
   onStarted_ = onStarted;
   onError_ = onError;
   onCompleted_ = onCompleted;

   // set up process options
   core::system::ProcessOptions options;
   options.workingDir = filebasePath.parent();
   options.detachSession = true;

   // set up callbacks
   core::system::ProcessCallbacks cb;
   cb.onContinue = boost::bind(&FilebaseHost::onContinue,
                               FilebaseHost::shared_from_this());
   cb.onStdout = boost::bind(&FilebaseHost::onStdout,
                             FilebaseHost::shared_from_this(),
                             _2);
   cb.onStderr = boost::bind(&FilebaseHost::onStderr,
                             FilebaseHost::shared_from_this(),
                             _2);
   cb.onExit =  boost::bind(&FilebaseHost::onCompleted,
                             FilebaseHost::shared_from_this(),
                             _1);

   // define the sentry file and URL to be sent to the filebase--it will take
   // care of creating the file and cleaning it up when the server exits
   std::vector<std::string> params;
   params.push_back("--sentry-file");
   params.push_back(sentryPath);
   params.push_back("--sentry-url");
   params.push_back("ws://" + session::options().wwwAddress());
   if (!initialDataPath.empty())
   {
      params.push_back("--initial-data");
      params.push_back(initialDataPath);
   }

   // run the filebase
   return supervisor.runProgram("filebase", params, options, cb);
}

bool FilebaseHost::onContinue()
{
   return true;
}

void FilebaseHost::onStdout(const std::string &output)
{
   // scrape the output to see if the filebase indicated that it's listening
   boost::regex portRegex("port (\\d{4})");
   boost::smatch match;
   if (boost::regex_search(output, match, portRegex))
   {
      int port = 0;
      port = safe_convert::stringTo<int>(match[1], port);
      if (port > 0 && onStarted_)
      {
         initialized_ = true;
         onStarted_(port);
      }
   }

   // if we haven't started successfully yet, save output
   if (!initialized_)
   {
      output_.append(output);
   }
}

void FilebaseHost::onStderr(const std::string &output)
{
   // if we haven't started successfully yet, save output
   if (!initialized_)
   {
      output_.append(output);
   }
}

void FilebaseHost::onCompleted(int exitStatus)
{
   // if the process exited without letting us know it's listening, emit an
   // error
   if (!initialized_)
   {
      if (onError_)
      {
         onError_(core::Error());
      }

      // write a log entry with the exit status and whatever output the
      // process produced before dying
      LOG_ERROR_MESSAGE("couldn't start filebase server; failed with exit "
                        "code " +
                        boost::lexical_cast<std::string>(exitStatus) + " "
                        "and output" + output_);
   }

   // run oncompleted callback if we have one
   if (onCompleted_)
   {
      onCompleted_();
   }
}

} // namespace collab
} // namespace modules
} // namespace session
} // namespace rstudio
