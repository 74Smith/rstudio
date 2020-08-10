/*
 * FileOutputStream.cpp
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

#include <impls/FileOutputStream.hpp>

#include <boost/bind.hpp>

#include <core/Thread.hpp>
#include <shared_core/SafeConvert.hpp>

#include <impls/ProcessSpawning.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace core;
using namespace core::system;

namespace {

Error fileExistsForUser(const FilePath& file, const std::string& user, bool* pWasFound)
{
   ProcessResult result;
   Error error = process_spawning::runCommand(
      "ls", { file.getAbsolutePath() }, user, &result);
   if (error)
      return error;

   *pWasFound = result.exitStatus == 0;

   if (!*pWasFound)
      LOG_DEBUG_MESSAGE(
         "'ls " +
         file.getAbsolutePath() +
         "' failed with error code (" +
         std::to_string(result.exitStatus) +
         ") and stderr \"" +
         result.stdErr + "\"");

   return Success();
}

} // anonymous namespace


FileOutputStream::FileOutputStream(AsioProcessSupervisor& supervisor,
                                   bool stream,
                                   const std::string& user,
                                   const FilePath& stdoutFile,
                                   const FilePath& stderrFile,
                                   boost::asio::io_service& ioService,
                                   OnOutputStreamDataFunc onData,
                                   OnOutputStreamErrorFunc onError,
                                   uint64_t maxWaitSeconds) :
   OutputStream(onData, onError),
   ioService_(ioService),
   supervisor_(supervisor),
   stream_(stream),
   user_(user),
   stdoutFile_(stdoutFile),
   stderrFile_(stderrFile),
   stopping_(false),
   stdoutExited_(false),
   stderrExited_(false),
   exitMask_(0),
   maxWaitSeconds_(maxWaitSeconds),
   fileFindRetryCount_(0),
   waitForFilesTimer(new boost::asio::deadline_timer(ioService_)),
   outputWritten_(false)
{
}

Error FileOutputStream::init()
{
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      boost::asio::post(
         ioService_,
         boost::bind(&FileOutputStream::onFileFindTimerCallback, boost::system::error_code(), weak_from_this()));
      if (!condVar_.timed_wait(
         lock,
         boost::posix_time::microsec_clock::universal_time() + boost::posix_time::seconds(maxWaitSeconds_),
         [this]() { return foundAllFiles(); }))
         waitForFilesTimer->cancel();
   }
   END_LOCK_MUTEX

   if (findFilesError_)
   {
      stopChildProcesses();
      return findFilesError_;
   }

   if (!stdoutFile_.isEmpty() && (stdoutChild_ == nullptr))
   {
      LOG_ERROR_MESSAGE("Could not find " + stdoutFile_.getAbsolutePath() + " within timeout.");
      stopChildProcesses();
      return fileNotFoundError(stdoutFile_, ERROR_LOCATION);
   }

   if (!stderrFile_.isEmpty() && (stderrChild_ == nullptr))
   {
      // If the only output requested was stderr, return an error - otherwise log a warning and proceed.
      if (stdoutFile_.isEmpty())
      {
         LOG_ERROR_MESSAGE("Could not find " + stderrFile_.getAbsolutePath() + " within timeout.");
         stopChildProcesses();
         return fileNotFoundError(stderrFile_, ERROR_LOCATION);
      }

      LOG_WARNING_MESSAGE("Could not find " + stderrFile_.getAbsolutePath() +
                          " within timeout. Some diagnostic information may be missing from the job output.");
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

void FileOutputStream::onExit(ProcessOutputType whichExited, int exitCode)
{
   bool errorOccurred = false, bothExited = false;
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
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

      if (whichExited == ProcessOutputType::Stdout)
      {
         stdoutExited_ = true;
         bothExited = stderrFile_.isEmpty() || stderrExited_;
      }
      else if (whichExited == ProcessOutputType::Stderr)
      {
         stderrExited_ = true;
         bothExited = stdoutFile_.isEmpty() || stdoutExited_;
      }
      else
      {
         // both exited since they were the same process
         bothExited = true;
      }

      errorOccurred = (exitMask_ != 0);

      // unlock - invocations of onError can lead to cleanup where we again acquire the lock
      // this can lead to recursive locking leading to deadlock
   }
   END_LOCK_MUTEX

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
   // we were told to end the stream, indicating that the process has terminated
   // however, we have no way of knowing when the job's final output will actually be available
   // to be read and delivered by our tail processes - simply wait around for a few more seconds
   // to give them some time to report the final output
   boost::shared_ptr<boost::asio::deadline_timer> timer =
         boost::make_shared<boost::asio::deadline_timer>(ioService_);
   timer->expires_from_now(boost::posix_time::seconds(2));
   timer->async_wait(boost::bind(&FileOutputStream::endStreamTimerCallback,
                                 shared_from_this(),
                                 timer));
}

void FileOutputStream::endStreamTimerCallback(boost::shared_ptr<boost::asio::deadline_timer>& timer)
{
   // we capture the deadline_timer ptr to ensure it stays alive so it can tick down
   timer.reset();

   endStreamImpl();
}

void FileOutputStream::endStreamImpl()
{
   stopChildProcesses();
   completeStream();
}

void FileOutputStream::onFileFindTimerCallback(
   const boost::system::error_code& ec,
   const boost::weak_ptr<FileOutputStream>& weak)
{
   // If the wait was canceled, just exit.
   if (ec == boost::asio::error::operation_aborted)
      return;

   if (SharedThis sharedThis = weak.lock())
   {
      UNIQUE_LOCK_MUTEX(sharedThis->mutex_, lock)
      {
         sharedThis->findFilesError_ = sharedThis->onFileFindTimer();
         if (sharedThis->findFilesError_)
         {
            sharedThis->condVar_.notify_all();
            return;
         }

         // If the file should be opened to stream its output it will be non-empty, so as long as one of the non-empty
         // files doesn't have a tail child process, keep trying.
         if ((!sharedThis->stdoutFile_.isEmpty() && (sharedThis->stdoutChild_ == nullptr)) ||
            (!sharedThis->stderrFile_.isEmpty() && (sharedThis->stderrChild_ == nullptr)))
         {
            // Backoff on checking for the file - wait 500 milliseconds more each time, until we hit half a second.
            // After that check every second.
            ++sharedThis->fileFindRetryCount_;
            boost::posix_time::time_duration waitTime;
            if (sharedThis->fileFindRetryCount_ < 10)
               waitTime = boost::posix_time::milliseconds(500 * sharedThis->fileFindRetryCount_);
            else
               waitTime = boost::posix_time::seconds(1);

            sharedThis->waitForFilesTimer->expires_from_now(waitTime);
            sharedThis->waitForFilesTimer->async_wait(
               boost::bind(&FileOutputStream::onFileFindTimerCallback, _1, weak));
         }
         else
         {
            sharedThis->condVar_.notify_all();
         }
      }
      END_LOCK_MUTEX
   }
}

Error FileOutputStream::onFileFindTimer()
{
   Error error = attemptTailFile(stdoutFile_, stdoutChild_);
   if (error)
      return error;

   return attemptTailFile(stderrFile_, stderrChild_);
}
bool FileOutputStream::foundAllFiles()
{
   return (stdoutFile_.isEmpty() || (stdoutChild_ != nullptr)) && (stderrFile_.isEmpty() || (stderrChild_ != nullptr));
}

Error FileOutputStream::attemptTailFile(
   const core::FilePath& file,
   boost::shared_ptr<core::system::AsioAsyncChildProcess>& child)
{

   if ((child == nullptr) && (!file.isEmpty()))
   {
      bool fileFound = false;
      Error error = fileExistsForUser(file, user_, &fileFound);
      if (error)
         return error;

      if (fileFound)
      {
         ProcessOptions options;
         options.threadSafe = true;

         // launch tail process to receive standard output data
         ProcessCallbacks stdoutCallbacks;
         stdoutCallbacks.onExit = boost::bind(
            &FileOutputStream::onExitCallback,
            boost::weak_ptr<FileOutputStream>(shared_from_this()),
            ProcessOutputType::Stdout,
            _1);

         stdoutCallbacks.onStdout = boost::bind(
            &FileOutputStream::reportOutputCallback,
            boost::weak_ptr<FileOutputStream>(shared_from_this()),
            ProcessOutputType::Stdout,
            _2);

         // launch tail process to get stdout data
         return process_spawning::runCommandAsync(
            supervisor_,
            buildTailCommand(file.getAbsolutePath()),
            user_,
            stdoutCallbacks,
            &child);
      }
   }

   return Success();
}

void FileOutputStream::stopChildProcesses()
{
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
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
   END_LOCK_MUTEX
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
