/*
* SlurmFileOutputStream.hpp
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

#ifndef LAUNCHER_IMPLS_SLURM_SLURM_FILE_OUTPUT_STREAM_HPP
#define LAUNCHER_IMPLS_SLURM_SLURM_FILE_OUTPUT_STREAM_HPP

#include <impls/FileOutputStream.hpp>

#include <boost/asio.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

class SlurmFileOutputStream : public FileOutputStream
{
public:
   SlurmFileOutputStream(core::system::AsioProcessSupervisor& supervisor,
                         bool stream,
                         const std::string& user,
                         const core::FilePath& stdoutFile,
                         const core::FilePath& stderrFile,
                         boost::asio::io_service& ioService,
                         OnOutputStreamDataFunc onData,
                         OnOutputStreamErrorFunc onError,
                         uint64_t maxWaitSeconds);

   virtual ~SlurmFileOutputStream() {}

   void endStream() override;

protected:
   void emitOutput(ProcessOutputType type, const std::string& output) override;

private:
   typedef boost::shared_ptr<SlurmFileOutputStream> SharedThis;

   // True if the stream end was found, false otherwise.
   bool emitAndRemoveStreamEnd(ProcessOutputType type, const std::string& output);

   boost::mutex mutex_;

   boost::shared_ptr<boost::asio::deadline_timer> streamEndTimer_;
   bool pastMetadata_;
   bool outStreamFinished_;
   bool errStreamFinished_;
   bool combinedOutput_;

   void endStreamCallback(const boost::system::error_code& ec);

};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
