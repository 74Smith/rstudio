/*
* SlurmFileOutputStream.cpp
*
* Copyright (C) 2020 by RStudio, PBC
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

#include "SlurmFileOutputStream.hpp"

#include <boost/regex.hpp>

#include <core/Thread.hpp>
#include <launcher/Util.hpp>

#include "Constants.hpp"
#include "Options.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

SlurmFileOutputStream::SlurmFileOutputStream(core::system::AsioProcessSupervisor& supervisor,
                                             bool stream,
                                             const std::string& user,
                                             const core::FilePath& stdoutFile,
                                             const core::FilePath& stderrFile,
                                             boost::asio::io_service& ioService,
                                             OnOutputStreamDataFunc onData,
                                             OnOutputStreamErrorFunc onError,
                                             uint64_t maxWaitSeconds) :
   FileOutputStream(supervisor, stream, user, stdoutFile, stderrFile, ioService, onData, onError, maxWaitSeconds),
   pastMetadata_(false),
   outStreamFinished_(false),
   errStreamFinished_(false),
   combinedOutput_(stdoutFile == stderrFile)
{
}

void SlurmFileOutputStream::endStream()
{
   LOCK_MUTEX(mutex_)
   {
      SharedThis instance = boost::static_pointer_cast<SlurmFileOutputStream>(shared_from_this());

      // As long as we haven't seen the last line of each stream (kStreamEndMagic) keep waiting for it for a maximum
      // of the configured number of seconds. If we hit the timeout before the stream(s) is/are finished, the
      // streamEndTimer_ will invoke the endStreamCallback, which will log some debug messages and then invoke the
      // FileOutputStream::endStreamImpl method. The FileOutputStream::endStreamImpl kills any running tail child
      // processes and then emits a final chunk of output to notify any listeners that the stream is complete.
      if (!(outStreamFinished_ && errStreamFinished_))
      {
         streamEndTimer_.reset(
            new boost::asio::deadline_timer(
               ioService_,
               boost::posix_time::seconds(options().maxOutputStreamSeconds())));
         streamEndTimer_->async_wait(
            boost::bind(
               &SlurmFileOutputStream::endStreamCallback,
               instance,
               boost::asio::placeholders::error));
      }
      else
      {
         FileOutputStream::endStreamImpl();
      }
   }
   END_LOCK_MUTEX
}

void SlurmFileOutputStream::emitOutput(ProcessOutputType type, const std::string& output)
{
   if ((type == ProcessOutputType::Stderr) || pastMetadata_)
   {
      bool foundEnd = emitAndRemoveStreamEnd(type, output);
      if (foundEnd)
      {
         if (type == ProcessOutputType::Mixed)
         {
            assert(combinedOutput_);
            outStreamFinished_ = errStreamFinished_ = true;
         }
         else if (type == ProcessOutputType::Stderr)
            errStreamFinished_ = true;
         else
            outStreamFinished_= true;
      }

      // After output has been emitted, notify that the stream is finished in a threadsafe way, if necessary.
      if (outStreamFinished_ && errStreamFinished_)
      {
         LOCK_MUTEX(mutex_)
         {
            if (streamEndTimer_.get() != nullptr)
               streamEndTimer_->cancel();
         }
         END_LOCK_MUTEX
      }
   }
   else
   {
      size_t metadataEnd = output.find('\n');
      if (metadataEnd != std::string::npos)
      {
         pastMetadata_ = true;
         if ((metadataEnd + 1) < output.size())
            emitOutput(type, output.substr(metadataEnd + 1));
      }
   }
}

void SlurmFileOutputStream::endStreamCallback(const boost::system::error_code&)
{
   LOCK_MUTEX(mutex_)
   {
      if (!outStreamFinished_)
         util::debugLog(
            []() { return "Standard Output Stream timed out while waiting for last line."; });
      if (!errStreamFinished_)
         util::debugLog(
            []() { return "Standard Error Stream timed out while waiting for last line."; });

      FileOutputStream::endStreamImpl();
   }
   END_LOCK_MUTEX
}

bool SlurmFileOutputStream::emitAndRemoveStreamEnd(ProcessOutputType type, const std::string& data)
{
   std::string regexExpr = "\n" kStreamEndMagic "$";
   if (combinedOutput_)
      regexExpr = "\n" kStreamEndMagic "\n" + regexExpr;

   boost::regex streamEndExpr(regexExpr);
   bool foundStreamEnd = boost::regex_search(data, streamEndExpr);
   size_t endPos = data.size();

   if (foundStreamEnd)
      endPos -= regexExpr.size();

   FileOutputStream::emitOutput(type, data.substr(0, endPos));
   return foundStreamEnd;
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
