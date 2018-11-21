/*
 * System.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include <boost/variant.hpp>

#include <core/system/System.hpp>

#include <core/FilePath.hpp>
#include <core/FileLogWriter.hpp>
#include <core/Hash.hpp>
#include <core/Log.hpp>
#include <core/LogOptions.hpp>
#include <core/SafeConvert.hpp>
#include <core/StderrLogWriter.hpp>

#include <core/system/Environment.hpp>

#ifndef _WIN32
#include <core/SyslogLogWriter.hpp>
#endif

namespace rstudio {
namespace core {
namespace system {
     
#ifdef _WIN32
#define kPathSeparator ";"
#else
#define kPathSeparator ":"
#endif


bool realPathsEqual(const FilePath& a, const FilePath& b)
{
   FilePath aReal, bReal;

   Error error = realPath(a, &aReal);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   error = realPath(b, &bReal);
   if (error)
   {
      LOG_ERROR(error);
      return false;
   }

   return aReal == bReal;
}

void addToSystemPath(const FilePath& path, bool prepend)
{
   std::string systemPath = system::getenv("PATH");
   if (prepend)
      systemPath = path.absolutePath() + kPathSeparator + systemPath;
   else
      systemPath = systemPath + kPathSeparator + path.absolutePath();
   system::setenv("PATH", systemPath);
}


int exitFailure(const Error& error, const ErrorLocation& loggedFromLocation)
{
   if (!error.expected())
      core::log::logError(error, loggedFromLocation);
   return EXIT_FAILURE;
}

int exitFailure(const std::string& errMsg,
                const ErrorLocation& loggedFromLocation)
{
   core::log::logErrorMessage(errMsg, loggedFromLocation);
   return EXIT_FAILURE;
}
   
int exitSuccess()
{
   return EXIT_SUCCESS;
}

std::string generateShortenedUuid()
{
   std::string uuid = core::system::generateUuid(false);
   return core::hash::crc32HexHash(uuid);
}

// main log writer for the binary
LogWriter* s_pLogWriter = NULL;

// lazy initalized named loggers
// these are secondary loggers to the main binary logger
// useful for isolating specific sections of code within the binary
std::vector<boost::shared_ptr<LogWriter> > s_secondaryLoggers;

// additional log writers
// these are created entirely in code and are not modifiable by the
// logging configuration file
std::vector<boost::shared_ptr<LogWriter> > s_logWriters;

// logging options representing the latest state of the logging configuration file
LogOptions* s_logOptions = NULL;

// mutex for logging synchronization
boost::mutex s_loggingMutex;

namespace {

// once_flag to ensure that log cleanup exit handler is only registered once
boost::once_flag s_once = BOOST_ONCE_INIT;

void cleanupLogger()
{
   if (s_pLogWriter)
      delete s_pLogWriter;
}

void registerLoggerCleanup()
{
   std::atexit(cleanupLogger);
}

void initializeMainLogWriter(const std::string& programIdentity)
{
   // requires prior synchronization

   int logLevel = s_logOptions->logLevel();
   int loggerType = s_logOptions->loggerType();

   // options currently only used for file logging
   LoggerOptions options = s_logOptions->loggerOptions();

   switch (loggerType)
   {
      case kLoggerTypeFile:
         s_pLogWriter = new FileLogWriter(programIdentity, logLevel, boost::get<FileLoggerOptions>(options));
         break;
      case kLoggerTypeStdErr:
         s_pLogWriter = new StderrLogWriter(programIdentity, logLevel);
         break;
      case kLoggerTypeSysLog:
      default:
#ifndef _WIN32
         s_pLogWriter = new SyslogLogWriter(programIdentity, logLevel);
#endif
         break;
   }
}

} // anonymous namespace

Error initLog(const std::string& programIdentity)
{
   // requires prior synchronization

   Error error = s_logOptions->read();
   if (error)
      return error;

   cleanupLogger();
   initializeMainLogWriter(programIdentity);

   // clear secondary loggers - they will be reconstructed lazily
   s_secondaryLoggers.clear();

   // register log cleanup routine
   boost::call_once(&registerLoggerCleanup, s_once);

   return Success();
}

Error initializeStderrLog(const std::string& programIdentity, int logLevel)
{
   LOCK_MUTEX(s_loggingMutex)
   {
      if (!s_logOptions)
      {
         // create default stderr logger options
         StdErrLoggerOptions options;
         s_logOptions = new LogOptions(programIdentity, logLevel, kLoggerTypeStdErr, options);
      }

      return initLog(programIdentity);
   }
   END_LOCK_MUTEX

   return Success();
}

Error initializeLog(const std::string& programIdentity,
                    int logLevel,
                    const FilePath& logDir)
{
   LOCK_MUTEX(s_loggingMutex)
   {
      if (!s_logOptions)
      {
         // create default file logger options
         FileLoggerOptions options;
         options.logDir = logDir;
         s_logOptions = new LogOptions(programIdentity, logLevel, kLoggerTypeFile, options);
      }

      return initLog(programIdentity);
   }
   END_LOCK_MUTEX

   return Success();
}

void setLogToStderr(bool logToStderr)
{
   LOCK_MUTEX(s_loggingMutex)
   {
      if (s_pLogWriter)
         s_pLogWriter->setLogToStderr(logToStderr);
   }
   END_LOCK_MUTEX
}

void addLogWriter(boost::shared_ptr<core::LogWriter> pLogWriter)
{
   s_logWriters.push_back(pLogWriter);
}

void log(LogLevel logLevel, const std::string& message)
{
   LOCK_MUTEX(s_loggingMutex)
   {
      if (s_pLogWriter)
         s_pLogWriter->log(logLevel, message);
   }
   END_LOCK_MUTEX

   // not synchronized because additional log writers are static
   // and do not change at run-time
   std::for_each(s_logWriters.begin(),
                 s_logWriters.end(),
                 boost::bind(&LogWriter::log, _1, logLevel, message));
}

std::string currentProcessPidStr()
{
   return safe_convert::numberToString(currentProcessId());
}

} // namespace system
} // namespace core
} // namespace rstudio

