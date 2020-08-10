/*
* SlurmFileOutputStream.cpp
*
* Copyright (C) 2019 by RStudio, PBC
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
   streamFinished_(false)
{
}

void SlurmFileOutputStream::endStream()
{
   boost::unique_lock<boost::mutex> lock(mutex_);
   SharedThis instance = boost::static_pointer_cast<SlurmFileOutputStream>(shared_from_this());

   if (!streamFinished_)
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

void SlurmFileOutputStream::emitOutput(ProcessOutputType type, const std::string& output)
{
   boost::regex streamEndExpr(kStreamEndMagic "$");
   bool foundStreamEnd = boost::regex_search(output, streamEndExpr);
   // If this is the stderr file or we're past the metadata section but haven't found the stream end separator, just
   // emit the output
   if ((type == ProcessOutputType::Stderr) || (pastMetadata_ && !foundStreamEnd))
      FileOutputStream::emitOutput(type, output);
   else if (pastMetadata_)
   {
      size_t endPos = output.size();
      if (foundStreamEnd)
      {
         endPos -= strlen(kStreamEndMagic) + 1;
         streamFinished_ = true;
      }

      // Emit output, if any.
      if (0 < endPos)
         FileOutputStream::emitOutput(type, output.substr(0, endPos));

      // After output has been emitted, notify that the stream is finished in a threadsafe way, if necessary.
      if (streamFinished_)
      {
         boost::unique_lock<boost::mutex> lock(mutex_);
         streamFinished_ = true;
         if (streamEndTimer_.get() != nullptr)
            streamEndTimer_->cancel();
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
   boost::unique_lock<boost::mutex> lock(mutex_);
   if (!streamFinished_)
      util::debugLog([]()
                     { return "Output Stream timed out while waiting for last line."; });

   FileOutputStream::endStreamImpl();

}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
