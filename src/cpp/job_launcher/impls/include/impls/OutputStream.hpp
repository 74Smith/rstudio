/*
 * OutputStream.hpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_OUTPUT_STREAM_HPP
#define LAUNCHER_IMPLS_OUTPUT_STREAM_HPP

#include <atomic>
#include <map>

#include <boost/enable_shared_from_this.hpp>
#include <boost/function.hpp>
#include <boost/thread/mutex.hpp>

#include <core/Error.hpp>
#include <core/json/RapidJsonRpc.hpp>
#include <core/system/PosixProcess.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

namespace json = core::rapid_json;

typedef boost::function<void(json::Object& object, bool complete)> OnOutputStreamDataFunc;
typedef boost::function<void()> OnOutputStreamErrorFunc;

enum class ProcessOutputType
{
   Stdout,
   Stderr,
   Mixed
};

class OutputStream
{
public:
   OutputStream(OnOutputStreamDataFunc onData, OnOutputStreamErrorFunc onError);
   virtual ~OutputStream() {}

   virtual core::Error init() = 0;

   bool removeRequestId(uint64_t requestId);
   virtual void endStream() = 0;

protected:
   OnOutputStreamDataFunc onData_;
   OnOutputStreamErrorFunc onError_;

   std::atomic<uint64_t> nextSeqId_;

   boost::mutex mutex_;
   bool cleanedUp_;

   void reportOutput(ProcessOutputType outputType, const std::string& output);
   void completeStream();
   uint64_t getNextSeqId();

   virtual void cleanup() = 0;
};

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_OUTPUT_STREAM_HPP
