/*
 * OutputStream.cpp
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

#include <boost/asio.hpp>
#include <boost/bind.hpp>

#include <core/SafeConvert.hpp>

#include "OutputStream.hpp"
#include "ProcessSpawning.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

using namespace core;
using namespace core::system;

OutputStream::OutputStream(AsioProcessSupervisor& supervisor, bool stream,
                           const std::string& user, const FilePath& stdoutFile, const FilePath& stderrFile,
                           OnOutputStreamDataFunc onData, OnOutputStreamErrorFunc onError) :
   supervisor_(supervisor), stream_(stream), user_(user), stdoutFile_(stdoutFile), stderrFile_(stderrFile),
   onData_(onData), onError_(onError), nextSeqId_(1), stopping_(false), stdoutExited_(false),
   stderrExited_(false), outputWritten_(false)
{
}

Error OutputStream::init()
{
   ProcessOptions options;
   options.threadSafe = true;

   std::string followStr = stream_ ? " -f " : " ";

   if (stdoutFile_ == stderrFile_)
   {
      ProcessCallbacks callbacks;

      callbacks.onExit = boost::bind(&OutputStream::onExitCallback,
                                     boost::weak_ptr<OutputStream>(shared_from_this()),
                                     OutputProcessType::Mixed, _1);

      // specify mixed output since we cannot determine if the data read from tail
      // is standard out or standard err
      callbacks.onStdout = boost::bind(&OutputStream::reportOutputCallback,
                                       boost::weak_ptr<OutputStream>(shared_from_this()),
                                       "mixed", _2);

      // launch tail to get the stdout/stderr
      Error error = process_spawning::runCommandAsync(supervisor_,
                                                      "tail -n +1" + followStr + stdoutFile_.absolutePath(),
                                                      user_, callbacks, &stdoutChild_);
      if (error)
         return error;
   }
   else
   {
      if (!stdoutFile_.empty())
      {
         // launch tail process to receive standard output data
         ProcessCallbacks stdoutCallbacks;
         stdoutCallbacks.onExit = boost::bind(&OutputStream::onExitCallback,
                                              boost::weak_ptr<OutputStream>(shared_from_this()),
                                              OutputProcessType::Stdout, _1);

         stdoutCallbacks.onStdout = boost::bind(&OutputStream::reportOutputCallback,
                                                boost::weak_ptr<OutputStream>(shared_from_this()),
                                                "stdout", _2);

         // launch tail process to get stdout data
         Error error = process_spawning::runCommandAsync(supervisor_,
                                                         "tail -n +1" + followStr + stdoutFile_.absolutePath(),
                                                         user_, stdoutCallbacks, &stdoutChild_);
         if (error)
            return error;
      }

      if (!stderrFile_.empty())
      {

         ProcessCallbacks stderrCallbacks;
         stderrCallbacks.onExit = boost::bind(&OutputStream::onExitCallback,
                                              boost::weak_ptr<OutputStream>(shared_from_this()),
                                              OutputProcessType::Stderr, _1);

         stderrCallbacks.onStdout = boost::bind(&OutputStream::reportOutputCallback,
                                                boost::weak_ptr<OutputStream>(shared_from_this()),
                                                "stderr", _2);

         // launch tail process to receive standard error data
         Error error = process_spawning::runCommandAsync(supervisor_,
                                                         "tail -n +1" + followStr + stderrFile_.absolutePath(),
                                                         user_, stderrCallbacks, &stderrChild_);
         if (error)
            return error;
      }
   }

   return Success();
}

void OutputStream::reportOutputCallback(const boost::weak_ptr<OutputStream>& weak,
                                        const std::string& outputType, const std::string& output)
{
   // invoke method if instance is still alive
   if (boost::shared_ptr<OutputStream> instance = weak.lock())
   {
      instance->reportOutput(outputType, output);
   }
}

void OutputStream::reportOutput(const std::string& outputType, const std::string& output)
{
   json::Object response;
   response["outputType"] = outputType;
   response["output"] = output;
   response["seqId"] = getNextSeqId();

   outputWritten_ = true;
   onData_(response, false);
}

void OutputStream::onExitCallback(const boost::weak_ptr<OutputStream>& weak,
                                  OutputProcessType whichExited, int exitCode)
{
   // invoke method if instance is still alive
   if (boost::shared_ptr<OutputStream> instance = weak.lock())
   {
      instance->onExit(whichExited, exitCode);
   }
}

void OutputStream::onExit(OutputProcessType whichExited, int exitCode)
{
   boost::unique_lock<boost::mutex> lock(mutex_);

   // if we are gracefully stopping, we don't care that our children exited
   if (stopping_)
      return;

   // however, if we didn't stop the process ourselves, something is wrong
   if (stream_)
   {
      // we only log in stream mode because if we are simply reading all output
      // for a finished job, it's not an error that the process will exit after
      // the output is written
      LOG_WARNING_MESSAGE("OutputStream tail process exited with code: " +
                          safe_convert::numberToString(exitCode));
   }

   // stop the stream if all of our collection processes have exited
   bool bothExited = false;

   if (whichExited == OutputProcessType::Stdout)
   {
      stdoutExited_ = true;
      bothExited = stderrFile_.empty() || stderrExited_;
   }
   else if (whichExited == OutputProcessType::Stderr)
   {
      stderrExited_ = true;
      bothExited = stdoutFile_.empty() || stdoutExited_;
   }
   else
   {
      // both exited since they were the same process
      bothExited = true;
   }

   if (bothExited)
   {
      if (!outputWritten_)
      {
         // we have not written any output, meaning the tail processes exited on initial invocation
         // this indicates that we were not able to read the output, almost certainly due to permissions
         // or missing output files - send an error
         onError_();
      }
      else
         completeStream(true);
   }
}

bool OutputStream::removeRequestId(uint64_t requestId)
{
   // OutputStream is not a multi-stream, meaning it can only have one request associated with it
   // this is because each stream needs to start from the beginning of the file output, therefore
   // streams cannot be aggregated (since every request starts at a different period in time)
   // this method is left here for generic stream canceling capability -
   // invoking this method simply stops this stream completely

   stopChildProcesses();
   completeStream(false);

   // return to indicate that we can be freed
   return true;
}

void OutputStream::endStream()
{
   stopChildProcesses();
   completeStream(true);
}

void OutputStream::stopChildProcesses()
{
   boost::unique_lock<boost::mutex> lock(mutex_);
   stopping_ = true;

   if (stdoutChild_)
   {
      Error error = process_spawning::terminateAsyncChild(user_, stdoutChild_);
      if (error)
         LOG_ERROR(error);

      // empty pointer so we do not attempt to stop process more than once
      stdoutChild_.reset();
   }

   if (stderrChild_)
   {
      Error error = process_spawning::terminateAsyncChild(user_, stderrChild_);
      if (error)
         LOG_ERROR(error);

      // empty pointer so we do not attempt to stop process more than once
      stderrChild_.reset();
   }
}

void OutputStream::completeStream(bool sendCancel)
{
   // report with an empty object (no output or type)
   json::Object response;
   response["seqId"] = getNextSeqId();

   if (sendCancel)
      onData_(response, true);
}

uint64_t OutputStream::getNextSeqId()
{
   return nextSeqId_.fetch_add(1);
}

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio
