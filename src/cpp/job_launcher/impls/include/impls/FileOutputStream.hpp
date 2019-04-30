/*
 * FileOutputStream.hpp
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

#ifndef LAUNCHER_IMPLS_FILE_OUTPUT_STREAM_HPP
#define LAUNCHER_IMPLS_FILE_OUTPUT_STREAM_HPP

#include <atomic>
#include <map>

#include <boost/enable_shared_from_this.hpp>
#include <boost/function.hpp>
#include <boost/thread/mutex.hpp>

#include <core/Error.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/PosixProcess.hpp>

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
                    OnOutputStreamDataFunc onData,
                    OnOutputStreamErrorFunc onError);

   FileOutputStream(core::system::AsioProcessSupervisor& supervisor,
                    bool stream,
                    const std::string& user,
                    const core::FilePath& stdoutFile,
                    const core::FilePath& stderrFile,
                    unsigned int streamKeepAliveSeconds,
                    boost::asio::io_service& ioService,
                    OnOutputStreamDataFunc onData,
                    OnOutputStreamErrorFunc onError);

   virtual ~FileOutputStream() {}

   core::Error init() override;
   void endStream() override;

protected:
   void cleanup() override;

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

   std::atomic<bool> outputWritten_;

   unsigned int keepAliveSeconds_;
   boost::asio::io_service* ioService_;

   void emitOutput(ProcessOutputType type, const std::string& output);
   static void reportOutputCallback(const boost::weak_ptr<FileOutputStream>& weak,
                                    ProcessOutputType outputType, const std::string& output);
   static void onExitCallback(const boost::weak_ptr<FileOutputStream>& weak,
                              ProcessOutputType whichExited, int exitCode);
   void onExit(ProcessOutputType whichExited, int exitCode);
   void stopChildProcesses();

   std::string buildTailCommand(const std::string& file);
};

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_FILE_OUTPUT_STREAM_HPP
