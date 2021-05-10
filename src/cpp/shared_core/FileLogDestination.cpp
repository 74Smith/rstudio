/*
 * FileLogDestination.cpp
 * 
 * Copyright (C) 2021 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant to the terms of a commercial license agreement
 * with RStudio, then this program is licensed to you under the following terms:
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
 * documentation files (the "Software"), to deal in the Software without restriction, including without limitation the
 * rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE
 * WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR
 * COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

#include <shared_core/FileLogDestination.hpp>

#include <boost/algorithm/string.hpp>
#include <boost/thread.hpp>

#include <vector>

#include <shared_core/Error.hpp>
#include <shared_core/Logger.hpp>

#ifndef _WIN32
#include <shared_core/system/PosixSystem.hpp>
#endif

namespace rstudio {
namespace core {
namespace log {

// FileLogOptions ======================================================================================================
FileLogOptions::FileLogOptions(FilePath in_directory) :
   m_directory(std::move(in_directory)),
   m_fileMode(s_defaultFileMode),
   m_maxSizeMb(s_defaultMaxSizeMb),
   m_doRotation(s_defaultDoRotation),
   m_includePid(s_defaultIncludePid)
{
}

FileLogOptions::FileLogOptions(
   FilePath in_directory,
   std::string in_fileMode,
   double in_maxSizeMb,
   bool in_doRotation,
   bool in_includePid) :
      m_directory(std::move(in_directory)),
      m_fileMode(std::move(in_fileMode)),
      m_maxSizeMb(in_maxSizeMb),
      m_doRotation(in_doRotation),
      m_includePid(in_includePid)
{
}

const FilePath& FileLogOptions::getDirectory() const
{
   return m_directory;
}

const std::string& FileLogOptions::getFileMode() const
{
   return m_fileMode;
}

double FileLogOptions::getMaxSizeMb() const
{
   return m_maxSizeMb;
}

bool FileLogOptions::doRotation() const
{
   return m_doRotation;
}

bool FileLogOptions::includePid() const
{
   return m_includePid;
}

// FileLogDestination ==================================================================================================
struct FileLogDestination::Impl
{
   Impl(const std::string& in_name, FileLogOptions in_options) :
      LogOptions(std::move(in_options)),
      LogName(in_name + ".log"),
      RotatedLogName(in_name + ".old.log")
   {
#ifndef _WIN32
      if (!LogOptions.getDirectory().exists())
      {
         // Create each directory listed in the final desired logging directory
         // with full permissions to ensure other process users can create logs
         // in the directory as well (otherwise the directory could end up only
         // writeable by root, for example)
         std::string pathStr = LogOptions.getDirectory().getAbsolutePath();
         std::vector<std::string> pathParts;
         boost::split(pathParts, pathStr, boost::is_any_of("/"));

         FilePath path("/");
         for (const auto& part : pathParts)
         {
            path = path.completeChildPath(part);
            if (!path.exists())
            {
               Error error = path.ensureDirectory();
               if (error)
                  return;

               LogOptions.getDirectory().changeFileMode(FileMode::ALL_READ_WRITE_EXECUTE);
            }
         }
      }
#else
      LogOptions.getDirectory().ensureDirectory();
#endif
   }

   ~Impl()
   {
      closeLogFile();
   }

   void closeLogFile()
   {
      if (LogOutputStream)
      {
         LogOutputStream->flush();
         LogOutputStream.reset();
      }
   }

   // Returns true if the log file was opened, false otherwise.
   bool openLogFile()
   {
      // We can't safely log in this function.
      Error error = LogOptions.getDirectory().completeChildPath(LogName, LogFile);
      if (error)
         return false;

      error = LogFile.ensureFile();
      if (error)
         return false;

#ifndef _WIN32
      // Attempt to change the file mode, but if this fails we will not prevent
      // the log entry from attempting to be written
      LogFile.changeFileMode(LogOptions.getFileMode());
#endif

      error = LogFile.openForWrite(LogOutputStream, false);
      if (error)
         return false;

      return true;
   }

   // Returns true if it is safe to log; false otherwise.
   bool rotateLogFile()
   {
      // Calculate the maximum size in bytes.
      const uintmax_t maxSize = 1048576.0 * LogOptions.getMaxSizeMb();

      // Only rotate if we're configured to rotate.
      if (LogOptions.doRotation())
      {
         // Convert MB to B for comparison.
         if (LogFile.getSize() >= maxSize)
         {
            FilePath rotatedLogFile = FilePath(LogOptions.getDirectory()).completeChildPath(RotatedLogName);

            // We can't safely log errors in this function because we'll end up in an infinitely recursive
            // rotateLogFile() call.
            Error error = rotatedLogFile.remove();
            if (error)
               return false;

            // Close the existing log file and then move it.
            closeLogFile();
            error = LogFile.move(rotatedLogFile);
            if (error)
               return false;

            // Now re-open the log file.
            if (!openLogFile())
               return false;
         }

         // we only sucessfully rotated (and thus are safe to log) if the
         // file size is now lower than the limit
         return LogFile.getSize() < maxSize;
      }
      else
      {
         // we are configured not to rotate logs, which means the log file can grow unboundedly large
         // thus, we are safe to log
         return true;
      }
   }

   FileLogOptions LogOptions;
   FilePath LogFile;
   std::string LogName;
   std::string RotatedLogName;
   boost::mutex Mutex;
   std::shared_ptr<std::ostream> LogOutputStream;
};

FileLogDestination::FileLogDestination(
   const std::string& in_id,
   LogLevel in_logLevel,
   LogMessageFormatType in_formatType,
   const std::string& in_programId,
   FileLogOptions in_logOptions,
   bool in_reloadable) :
      ILogDestination(in_id, in_logLevel, in_formatType, in_reloadable),
      m_impl(new Impl(in_programId, std::move(in_logOptions)))
{
}

FileLogDestination::~FileLogDestination()
{
   if (m_impl->LogOutputStream.get())
      m_impl->LogOutputStream->flush();
}

void FileLogDestination::refresh(const RefreshParams& in_refreshParams)
{
   // Close the log file to ensure that if we just forked old FDs are cleared out
   m_impl->closeLogFile();

#ifndef _WIN32
   if (in_refreshParams.newUser)
   {
      // If we can, change the log owner to the currently running user id to ensure
      // that we can continue writing to the log if we just changed our running user
      m_impl->LogFile.changeOwnership(in_refreshParams.newUser.get());
   }
#endif
}

void FileLogDestination::writeLog(LogLevel in_logLevel, const std::string& in_message)
{
   // Don't write logs that are more detailed than the configured maximum.
   if (in_logLevel > m_logLevel)
      return;

   // Lock the mutex before attempting to write.
   try
   {
      boost::lock_guard<boost::mutex> lock(m_impl->Mutex);

      // Open the log file if it's not open. If it fails to open, log nothing.
      if (!m_impl->openLogFile())
         return;

      // Rotate the log file if necessary. If it fails to rotate, log nothing.
      if (!m_impl->rotateLogFile())
         return;

      (*m_impl->LogOutputStream) << in_message;
      m_impl->LogOutputStream->flush();

      // If the output stream has bad state after writing, it might have been closed. Try re-opening it and writing the
      // message again. Often it is not possible to tell that a stream has failed until a write is attempted.
      if (!m_impl->LogOutputStream->good())
      {
         if (!m_impl->openLogFile())
            return;

         (*m_impl->LogOutputStream) << in_message;
         m_impl->LogOutputStream->flush();
      }
   }
   catch (...)
   {
      // Swallow exceptions because we'd trigger recursive logging otherwise.
   }
}

} // namespace log
} // namespace core
} // namespace rstudio

