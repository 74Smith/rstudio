/*
 * FileOutputStream.hpp
 *
 * Copyright (C) 2017-18 by RStudio, PBC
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

#ifndef LAUNCHER_IMPLS_FILE_OUTPUT_STREAM_HPP
#define LAUNCHER_IMPLS_FILE_OUTPUT_STREAM_HPP

#include <atomic>
#include <map>

#include <boost/asio.hpp>
#include <boost/enable_shared_from_this.hpp>
#include <boost/function.hpp>
#include <boost/thread/condition_variable.hpp>
#include <boost/thread/mutex.hpp>

#include <shared_core/Error.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/PosixProcess.hpp>
#include <core/WeakCallback.hpp>

#include <impls/OutputStream.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

class FileOutputStream : public OutputStream,
                         public boost::enable_shared_from_this<FileOutputStream>
{
public:
   FileOutputStream(core::system::AsioProcessSupervisor& supervisor,
                    bool stream,
                    const std::string& user,
                    const core::FilePath& stdoutFile,
                    const core::FilePath& stderrFile,
                    boost::asio::io_service& ioService,
                    OnOutputStreamDataFunc onData,
                    OnOutputStreamErrorFunc onError,
                    uint64_t maxWaitSeconds = 10);

   virtual ~FileOutputStream() {}

   core::Error init() override;
   void endStream() override;

protected:
   void cleanup() override;
   void endStreamImpl();

   virtual void emitOutput(ProcessOutputType type, const std::string& output);

   boost::asio::io_service& ioService_;

private:
   typedef boost::shared_ptr<FileOutputStream> SharedThis;

   core::system::AsioProcessSupervisor& supervisor_;
   bool stream_;
   std::string user_;
   core::FilePath stdoutFile_;
   core::FilePath stderrFile_;

   boost::shared_ptr<core::system::AsioAsyncChildProcess> stdoutChild_;
   boost::shared_ptr<core::system::AsioAsyncChildProcess> stderrChild_;

   boost::mutex mutex_;
   bool stopping_;
   bool stdoutExited_;
   bool stderrExited_;
   int exitMask_;

   uint64_t maxWaitSeconds_;
   boost::posix_time::ptime startTime_;
   uint64_t fileFindRetryCount_;
   bool stdoutFound_;
   bool stderrFound_;
   boost::shared_ptr<boost::asio::deadline_timer> waitForFilesTimer_;

   bool outputWritten_;

   static void reportOutputCallback(const boost::weak_ptr<FileOutputStream>& weak,
                                    ProcessOutputType outputType, const std::string& output);

   static void onFileFindTimerCallback(
      const boost::system::error_code& ec,
      const boost::weak_ptr<FileOutputStream>& weak);
   void onFileFindTimer();

   core::Error tailFile(
      const core::FilePath& file,
      ProcessOutputType outputType,
      boost::shared_ptr<core::system::AsioAsyncChildProcess>& child);

   void stopChildProcesses();
   void stopChildProcesses(const boost::unique_lock<boost::mutex>& lock);

   std::string buildTailCommand(const std::string& file);

   void endStreamTimerCallback(boost::shared_ptr<boost::asio::deadline_timer>& timer);

   WEAK_CALLBACK_DECL(FileOutputStream,
                      onExit,
                      ProcessOutputType, outputType,
                      int, exitCode);
};

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_FILE_OUTPUT_STREAM_HPP
