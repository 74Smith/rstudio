/*
 * OutputStream.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_IMPLS_LOCAL_OUTPUT_STREAM_HPP
#define SPAWNER_IMPLS_LOCAL_OUTPUT_STREAM_HPP

#include <atomic>
#include <map>

#include <boost/enable_shared_from_this.hpp>
#include <boost/function.hpp>
#include <boost/thread/mutex.hpp>

#include <core/Error.hpp>
#include <core/json/JsonRpc.hpp>
#include <core/system/PosixProcess.hpp>

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

typedef boost::function<void(core::json::Object& object, bool complete)> OnOutputStreamDataFunc;
typedef boost::function<void()> OnOutputStreamErrorFunc;

class OutputStream : public boost::enable_shared_from_this<OutputStream>
{
public:
   OutputStream(core::system::AsioProcessSupervisor& supervisor, bool stream,
                const std::string& user, const core::FilePath& stdoutFile, const core::FilePath& stderrFile,
                OnOutputStreamDataFunc onData, OnOutputStreamErrorFunc onError);

   core::Error init();
   bool removeRequestId(uint64_t requestId);
   void endStream();

private:
   enum class OutputProcessType
   {
      Stdout,
      Stderr,
      Mixed
   };

   core::system::AsioProcessSupervisor& supervisor_;
   bool stream_;
   std::string user_;
   core::FilePath stdoutFile_;
   core::FilePath stderrFile_;
   OnOutputStreamDataFunc onData_;
   OnOutputStreamErrorFunc onError_;

   std::atomic<uint64_t> nextSeqId_;

   boost::shared_ptr<core::system::AsioAsyncChildProcess> stdoutChild_;
   boost::shared_ptr<core::system::AsioAsyncChildProcess> stderrChild_;

   boost::mutex mutex_;
   bool stopping_;
   bool stdoutExited_;
   bool stderrExited_;
   std::atomic<bool> outputWritten_;

   static void reportOutputCallback(const boost::weak_ptr<OutputStream>& weak,
                                    const std::string& outputType, const std::string& output);
   void reportOutput(const std::string& outputType, const std::string& output);
   static void onExitCallback(const boost::weak_ptr<OutputStream>& weak,
                              OutputProcessType whichExited, int exitCode);
   void onExit(OutputProcessType whichExited, int exitCode);
   void stopChildProcesses();
   void completeStream(bool sendCancel);
   uint64_t getNextSeqId();
};

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_OUTPUT_STREAM_HPP
