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
                                             boost::asio::io_service& ioService,
                                             OnOutputStreamDataFunc onData,
                                             OnOutputStreamErrorFunc onError) :
   FileOutputStream(supervisor, stream, user, stdoutFile, stderrFile, onData, onError),
   keepAliveSeconds_(streamKeepAliveSeconds),
   ioService_(ioService)
{
}

void SlurmFileOutputStream::endStream()
{
   SharedThis instance = boost::static_pointer_cast<SlurmFileOutputStream>(shared_from_this());
   keepAliveTimer_.reset(
      new boost::asio::deadline_timer(ioService_, boost::posix_time::seconds(keepAliveSeconds_)));

   keepAliveTimer_->async_wait(
      [instance](const boost::system::error_code&)
      {
         // Ignore the error code, we want to stop the stream regardless.
         instance->doEndStream();
      });
}

void SlurmFileOutputStream::emitOutput(ProcessOutputType type, const std::string& output)
{
   boost::regex streamEndExpr(kStreamEndMagic "$");

   if ((type != ProcessOutputType::Stderr) && boost::regex_search(output, streamEndExpr))
   {
      doEmitOutput(type, output.substr(0, output.length() - strlen(kStreamEndMagic)));
   }
   else
      doEmitOutput(type, output);
}

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
