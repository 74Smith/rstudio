/*
 * FileOutputStream.cpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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
#include <core/system/Environment.hpp>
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
   Error error = process_spawning::runCommand("ls", { file.getAbsolutePath() }, user, &result);
   if (error)
      return error;

   *pWasFound = result.exitStatus == 0;

   if (result.exitStatus == 127)
   {
      // Process spawning will add :/bin to the path since we didn't explicitly pass it in the environment parameter.
      std::string path = core::system::getenv("PATH").append(":/bin");
      LOG_DEBUG_MESSAGE(
         "The 'ls' executable could not be found. Please verify that the 'ls' executable "
         "exists and has appropriate permissions on the PATH: \"" + path + "\"");
   }
   else if (!*pWasFound)
   {
      LOG_DEBUG_MESSAGE(
         "'ls " +
         file.getAbsolutePath() +
         "' failed with error code (" +
         std::to_string(result.exitStatus) +
         ") and stderr \"" +
         result.stdErr + "\"");
   }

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
   startTime_(boost::posix_time::not_a_date_time),
   fileFindRetryCount_(0),
   stdoutFound_(stdoutFile_.isEmpty()),
   stderrFound_(stderrFile_.isEmpty()),
   waitForFilesTimer_(new boost::asio::deadline_timer(ioService_)),
   outputWritten_(false)
{
}

Error FileOutputStream::init()
{
   boost::asio::post(
      ioService_,
      boost::bind(&FileOutputStream::onFileFindTimerCallback, boost::system::error_code(), weak_from_this()));

   return Success();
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
         sharedThis->onFileFindTimer();
   }
}

void FileOutputStream::onFileFindTimer()
{
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      if (startTime_.is_not_a_date_time())
         startTime_ = boost::posix_time::microsec_clock::universal_time();

      if (!stdoutFound_)
      {
         Error error = fileExistsForUser(stdoutFile_, user_, &stdoutFound_);
         if (error)
         {
            LOG_ERROR(error);

            // need to give up the lock before invoking onError
            lock.unlock();

            onError_();
            return;
         }

         stderrFound_ = (stdoutFile_ == stderrFile_) ? stdoutFound_ : stderrFound_;
      }

      if (!stderrFound_)
      {
         Error error = fileExistsForUser(stderrFile_, user_, &stderrFound_);
         if (error)
         {
            LOG_ERROR(error);

            lock.unlock();

            onError_();
            return;
         }
      }

      // check for file existence if not already found
      if (!stdoutFound_ || !stderrFound_)
      {
         // determine if we should keep checking for file existence, or if the timeout has been reached
         boost::posix_time::ptime now = boost::posix_time::microsec_clock::universal_time();
         if (now - startTime_ > boost::posix_time::seconds(maxWaitSeconds_))
         {
            // timeout has been reached - return failure
            if (!stdoutFound_)
            {
               LOG_ERROR_MESSAGE("Could not find " + stdoutFile_.getAbsolutePath() + " within timeout.");
            }

            if (!stderrFound_)
            {
               LOG_ERROR_MESSAGE("Could not find " + stderrFile_.getAbsolutePath() + " within timeout.");
            }

            lock.unlock();

            onError_();
            return;
         }

         // timeout not yet elapsed
         // Backoff on checking for the file - wait 500 milliseconds more each time, until we hit half a second.
         // After that check every second.
         ++fileFindRetryCount_;
         boost::posix_time::time_duration waitTime;
         if (fileFindRetryCount_ < 10)
            waitTime = boost::posix_time::milliseconds(50 * fileFindRetryCount_);
         else
            waitTime = boost::posix_time::seconds(1);

         waitForFilesTimer_->expires_from_now(waitTime);
         waitForFilesTimer_->async_wait(
            boost::bind(&FileOutputStream::onFileFindTimerCallback, _1, weak_from_this()));
      }
      else
      {
         if (stdoutFile_ == stderrFile_)
         {
            Error error = tailFile(stdoutFile_, ProcessOutputType::Mixed, stdoutChild_);
            if (error)
            {
               LOG_ERROR(error);

               // ensure previously successful running tail command is stopped
               stopChildProcesses(lock);

               // need to give up the lock before invoking onError
               lock.unlock();

               onError_();
               return;
            }
         }
         else
         {
            Error stdoutError = tailFile(stdoutFile_, ProcessOutputType::Stdout, stdoutChild_);
            if (stdoutError)
            {
               LOG_ERROR(stdoutError);
            }

            Error stderrError = tailFile(stderrFile_, ProcessOutputType::Stderr, stderrChild_);
            if (stderrError)
            {
               LOG_ERROR(stderrError);
            }

            if (stdoutError || stderrError)
            {
               // ensure previously successful running tail command is stopped
               stopChildProcesses(lock);

               lock.unlock();
               onError_();

               return;
            }
         }
      }
   }
   END_LOCK_MUTEX
}

Error FileOutputStream::tailFile(
   const core::FilePath& file,
   ProcessOutputType outputType,
   boost::shared_ptr<core::system::AsioAsyncChildProcess>& child)
{
   if ((child == nullptr) && (!file.isEmpty()))
   {
      ProcessCallbacks callbacks;
      callbacks.onExit = boost::bind(
         &FileOutputStream::onExitCallback,
         boost::weak_ptr<FileOutputStream>(shared_from_this()),
         outputType,
         _1);

      callbacks.onStdout = boost::bind(
         &FileOutputStream::reportOutputCallback,
         boost::weak_ptr<FileOutputStream>(shared_from_this()),
         outputType,
         _2);

      return process_spawning::runCommandAsync(
         supervisor_,
         buildTailCommand(file.getAbsolutePath()),
         user_,
         callbacks,
         &child);
   }

   return Success();
}

void FileOutputStream::reportOutputCallback(const boost::weak_ptr<FileOutputStream>& weak,
                                            ProcessOutputType outputType,
                                            const std::string& output)
{
   // invoke method if instance is still alive
   if (boost::shared_ptr<FileOutputStream> instance = weak.lock())
   {
      instance->emitOutput(outputType, output);
   }
}

void FileOutputStream::emitOutput(ProcessOutputType outputType, const std::string& output)
{
   // require a mutex lock here to indicate that we have written output - this ensures that
   // all output streams are successfully initialized (being tailed) before any output is written
   // so that we can properly cancel the stream if there are any errors during asynchronous initialization
   //
   // if such an error has occurred and we ended the stream previously, we drop this output and do not report
   // it as this stream will be cleaned up soon
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      if (stopping_)
         return;
      outputWritten_ = true;
   }
   END_LOCK_MUTEX

   // mutex lock not necessary when reporting output - reporting output is thread-safe
   // and causes output to be queued
   reportOutput(outputType, output);
}

void FileOutputStream::onExit(ProcessOutputType whichExited, int exitCode)
{
   bool errorOccurred = false, bothExited = false, outputWritten = false;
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
      outputWritten = outputWritten_;

      if (bothExited)
      {
         // both processes exited - we are now going to be stopping the stream
         // ensure no more output is written
         //
         // the AsioAsyncChildProcess should ensure that all output streams are
         // fully processed before invoking the exit callback (which we are in)
         // but we do this to ensure correct ordering of events, i.e. no more streaming data
         // after a stream has finished
         stopping_ = true;
      }

      // unlock - invocations of onError can lead to cleanup where we again acquire the lock
      // this can lead to recursive locking leading to deadlock
   }
   END_LOCK_MUTEX

   if (bothExited)
   {
      if (!outputWritten && errorOccurred)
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

void FileOutputStream::stopChildProcesses()
{
   UNIQUE_LOCK_MUTEX(mutex_, lock)
   {
      stopChildProcesses(lock);
   }
   END_LOCK_MUTEX
}

void FileOutputStream::stopChildProcesses(const boost::unique_lock<boost::mutex>& lock)
{
   BOOST_ASSERT(lock.owns_lock());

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
