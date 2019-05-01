/*
* SlurmFileOutputStream.cpp
*
* Copyright (C) 2019 by RStudio, Inc.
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
                                             unsigned int streamKeepAliveSeconds,
                                             OnOutputStreamDataFunc onData,
                                             OnOutputStreamErrorFunc onError) :
   FileOutputStream(supervisor, stream, user, stdoutFile, stderrFile, onData, onError),
   keepAliveSeconds_(streamKeepAliveSeconds),
   streamFinished_(false)
{
}

void SlurmFileOutputStream::endStream()
{
   boost::unique_lock<boost::mutex> lock(mutex_);
   if (!streamFinished_ && (keepAliveSeconds_ > 0))
   {
      SharedThis instance = boost::static_pointer_cast<SlurmFileOutputStream>(shared_from_this());
      bool finished = streamEndSignal_.timed_wait<boost::posix_time::seconds>(
         lock,
         boost::posix_time::seconds(keepAliveSeconds_),
         [instance]()
         {
            return instance->streamFinished_;
         });

      if (!finished)
         util::debugLog([]() { return "Timed out while waiting for job output stream to complete."; });
   }
   else if (!streamFinished_)
   {
      streamEndSignal_.wait(lock);
   }

   doEndStream();
}

void SlurmFileOutputStream::emitOutput(ProcessOutputType type, const std::string& output)
{
   boost::regex streamEndExpr(kStreamEndMagic "$");

   if ((type != ProcessOutputType::Stderr) && boost::regex_search(output, streamEndExpr))
   {
      doEmitOutput(type, output.substr(0, output.length() - strlen(kStreamEndMagic)));

      boost::unique_lock<boost::mutex> lock(mutex_);
      streamFinished_ = true;
      streamEndSignal_.notify_all();
   }
   else
      doEmitOutput(type, output);
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
