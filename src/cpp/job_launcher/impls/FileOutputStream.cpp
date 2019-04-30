/*
 * FileOutputStream.cpp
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

#include <impls/FileOutputStream.hpp>

#include <boost/asio.hpp>
#include <boost/bind.hpp>

#include <core/SafeConvert.hpp>

#include <impls/ProcessSpawning.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace core;
using namespace core::system;

FileOutputStream::FileOutputStream(AsioProcessSupervisor& supervisor,
                                   bool stream,
                                   const std::string& user,
                                   const FilePath& stdoutFile,
                                   const FilePath& stderrFile,
                                   OnOutputStreamDataFunc onData,
                                   OnOutputStreamErrorFunc onError) :
   OutputStream(onData, onError),
   supervisor_(supervisor),
   stream_(stream),
   user_(user),
   stdoutFile_(stdoutFile),
   stderrFile_(stderrFile),
   stopping_(false),
   stdoutExited_(false),
   stderrExited_(false),
   exitMask_(0),
   outputWritten_(false),
   keepAliveSeconds_(0),
   ioService_(NULL)
{
}

FileOutputStream::FileOutputStream(AsioProcessSupervisor& supervisor,
                                   bool stream,
                                   const std::string& user,
                                   const FilePath& stdoutFile,
                                   const FilePath& stderrFile,
                                   unsigned int streamKeepAliveSeconds,
                                   boost::asio::io_service& ioService,
                                   OnOutputStreamDataFunc onData,
                                   OnOutputStreamErrorFunc onError) :
   OutputStream(onData, onError),
   supervisor_(supervisor),
   stream_(stream),
   user_(user),
   stdoutFile_(stdoutFile),
   stderrFile_(stderrFile),
   stopping_(false),
   stdoutExited_(false),
   stderrExited_(false),
   exitMask_(0),
   outputWritten_(false),
   keepAliveSeconds_(streamKeepAliveSeconds),
   ioService_(&ioService)
{
}

Error FileOutputStream::init()
{
   ProcessOptions options;
   options.threadSafe = true;

   if (stdoutFile_ == stderrFile_)
   {
      ProcessCallbacks callbacks;

      callbacks.onExit = boost::bind(&FileOutputStream::onExitCallback,
                                     boost::weak_ptr<FileOutputStream>(shared_from_this()),
                                     ProcessOutputType::Mixed, _1);

      // specify mixed output since we cannot determine if the data read from tail
      // is standard out or standard err
      callbacks.onStdout = boost::bind(&FileOutputStream::reportOutputCallback,
                                       boost::weak_ptr<FileOutputStream>(shared_from_this()),
                                       ProcessOutputType::Mixed, _2);

      // launch tail to get the stdout/stderr
      Error error = process_spawning::runCommandAsync(supervisor_,
                                                      buildTailCommand(stdoutFile_.absolutePath()),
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
         stdoutCallbacks.onExit = boost::bind(&FileOutputStream::onExitCallback,
                                              boost::weak_ptr<FileOutputStream>(shared_from_this()),
                                              ProcessOutputType::Stdout, _1);

         stdoutCallbacks.onStdout = boost::bind(&FileOutputStream::reportOutputCallback,
                                                boost::weak_ptr<FileOutputStream>(shared_from_this()),
                                                ProcessOutputType::Stdout, _2);

         // launch tail process to get stdout data
         Error error = process_spawning::runCommandAsync(supervisor_,
                                                         buildTailCommand(stdoutFile_.absolutePath()),
                                                         user_, stdoutCallbacks, &stdoutChild_);
         if (error)
            return error;
      }

      if (!stderrFile_.empty())
      {

         ProcessCallbacks stderrCallbacks;
         stderrCallbacks.onExit = boost::bind(&FileOutputStream::onExitCallback,
                                              boost::weak_ptr<FileOutputStream>(shared_from_this()),
                                              ProcessOutputType::Stderr, _1);

         stderrCallbacks.onStdout = boost::bind(&FileOutputStream::reportOutputCallback,
                                                boost::weak_ptr<FileOutputStream>(shared_from_this()),
                                                ProcessOutputType::Stderr, _2);

         // launch tail process to receive standard error data
         Error error = process_spawning::runCommandAsync(supervisor_,
                                                         buildTailCommand(stderrFile_.absolutePath()),
                                                         user_, stderrCallbacks, &stderrChild_);
         if (error)
            return error;
      }
   }

   return Success();
}

void FileOutputStream::reportOutputCallback(const boost::weak_ptr<FileOutputStream>& weak,
                                             ProcessOutputType outputType, const std::string& output)
{
   // invoke method if instance is still alive
   if (boost::shared_ptr<FileOutputStream> instance = weak.lock())
   {
      instance->emitOutput(outputType, output);
   }
}

void FileOutputStream::emitOutput(ProcessOutputType outputType, const std::string& output)
{
   outputWritten_ = true;
   reportOutput(outputType, output);
}

void FileOutputStream::onExitCallback(const boost::weak_ptr<FileOutputStream>& weak,
                                       ProcessOutputType whichExited, int exitCode)
{
   // invoke method if instance is still alive
   if (boost::shared_ptr<FileOutputStream> instance = weak.lock())
   {
      instance->onExit(whichExited, exitCode);
   }
}

void FileOutputStream::onExit(ProcessOutputType whichExited, int exitCode)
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

   exitMask_ |= exitCode;

   // stop the stream if all of our collection processes have exited
   bool bothExited = false;

   if (whichExited == ProcessOutputType::Stdout)
   {
      stdoutExited_ = true;
      bothExited = stderrFile_.empty() || stderrExited_;
   }
   else if (whichExited == ProcessOutputType::Stderr)
   {
      stderrExited_ = true;
      bothExited = stdoutFile_.empty() || stdoutExited_;
   }
   else
   {
      // both exited since they were the same process
      bothExited = true;
   }

   bool errorOccurred = (exitMask_ != 0);

   // unlock - invocations of onError can lead to cleanup where we again acquire the lock
   // this can lead to recursive locking leading to deadlock
   lock.unlock();

   if (bothExited)
   {
      if (!outputWritten_ && errorOccurred)
      {
         // we have not written any output and at least one tail process
         // exited with a non-zero exit status
         // this indicates that we were not able to read the output, almost certainly due to permissions
         // or missing output files - send an error
         onError_();
      }
      else
         completeStream();
   }
}

void FileOutputStream::cleanup()
{
   stopChildProcesses();
}

void FileOutputStream::endStream()
{
   if ((keepAliveSeconds_ > 0) && (ioService_ != NULL))
   {
      SharedThis instance = shared_from_this();
      boost::shared_ptr<boost::asio::deadline_timer> waitTimer(
         new boost::asio::deadline_timer(
            *ioService_,
            boost::posix_time::seconds(keepAliveSeconds_)));
      waitTimer->async_wait([instance, waitTimer](const boost::system::error_code&)
      {
         instance->stopChildProcesses();
         instance->completeStream();
      });
}
   else
   {
      stopChildProcesses();
      completeStream();
   }
}

void FileOutputStream::stopChildProcesses()
{
   boost::unique_lock<boost::mutex> lock(mutex_);
   stopping_ = true;

   if (stdoutChild_)
   {
      Error error = process_spawning::terminateAsyncChild(stdoutChild_);
      if (error)
         LOG_ERROR(error);

      // empty pointer so we do not attempt to stop process more than once
      stdoutChild_.reset();
   }

   if (stderrChild_)
   {
      Error error = process_spawning::terminateAsyncChild(stderrChild_);
      if (error)
         LOG_ERROR(error);

      // empty pointer so we do not attempt to stop process more than once
      stderrChild_.reset();
   }
}

std::string FileOutputStream::buildTailCommand(const std::string& file)
{
   // Base tail command
   std::string tailCommand = "tail -n +1";
   tailCommand += (stream_ ? " -f " : " ");
   tailCommand += "\"" + file + "\"";

   return tailCommand;
}

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
