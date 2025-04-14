/*
 * ZipUtil.cpp
 *
 * Copyright (C) 2025 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <core/ZipUtil.hpp>

#include <shared_core/FilePath.hpp>
#include <core/system/Process.hpp>

#include <boost/system/error_code.hpp>

namespace rstudio {
namespace core {
namespace zip {
namespace errc {
enum errc_t
{
   Success = 0,
   Unknown = 1,
   UnexpectedEnd = 2,
   FormatError,
   MemoryAllocationError,
   SevereFormatError,
   TooLarge,
   InvalidCommentFormat,
   OutOfMemory,
   AbortedError,
   TempFileError,
   ReadSeekError,
   NothingToDo,
   EmptyZipFile,
   WriteError,
   CreateError,
   InvalidArgument,
   OpenError = 18,
   CompileOptionError,
};

} // namespace errc
} // namespace zip
} // namespace core
} // namespace rstudio


namespace RSTUDIO_BOOST_NAMESPACE {
namespace system {
template <>
struct is_error_code_enum<rstudio::core::zip::errc::errc_t> : std::true_type {};
} // namespace system
} // namespace boost

namespace rstudio {
namespace core {
namespace zip {
   
namespace {
class ZipErrorCategory : public boost::system::error_category
{
public:
   const char* name() const noexcept override
   {
      return "zip";
   }

   std::string message(int ev) const override
   {
      switch (static_cast<errc::errc_t>(ev))
      {
         case errc::UnexpectedEnd:
            return "Unexpected end of zip file";
         case errc::FormatError:
            return "Format error in zip file";
         case errc::MemoryAllocationError:
            return "Unable to allocate memory for one or more buffers";
         case errc::SevereFormatError:
            return "Severe format error in zip file detected";
         case errc::TooLarge:
            return "Input file is too large to be processed";
         case errc::InvalidCommentFormat:
            return "Invalid comment format in zip file";
         case errc::OutOfMemory:
            return "Out of memory while processing zip file or zip -T failed";
         case errc::AbortedError:
            return "Operation aborted";
         case errc::TempFileError:
            return "An error occurred while using a temporary file";
         case errc::ReadSeekError:
            return "Error while reading or seeking";
         case errc::NothingToDo:
            return "No files to process";
         case errc::EmptyZipFile:
            return "zip file is empty or missing";
         case errc::WriteError:
            return "Error writing to a file";
         case errc::CreateError:
            return "Unable to create a file to write to";
         case errc::InvalidArgument:
            return "Invalid command line arguments provided";
         case errc::OpenError:
            return "Unable to open the specified file";
         case errc::CompileOptionError:
            return "zip was compiled with unsupported options for this operating system";
         default:
            return "Unknown zip error";
      }
   }
};

const boost::system::error_category& zip_category()
{
   static ZipErrorCategory instance;
   return instance;
}

Error zipError(errc::errc_t code, const std::string& description, const ErrorLocation& location)
{
   return Error(code, description, location);
}

} // anonymous namespace

namespace errc {

boost::system::error_code make_error_code(errc_t e)
{
   return {static_cast<int>(e), zip_category()};
}

} // namespace errc



Error createZip(const FilePath& path,
                   const std::string& zipFileName,
                   bool includeRootFolder /* = true */)
{
#ifdef __linux__
   if (path.isEmpty())
      return systemError(
         boost::system::errc::invalid_argument,
         "Cannot create zip file for empty folder path: " + path.getAbsolutePath(),
         ERROR_LOCATION);

   if (zipFileName.empty())
      return zipError(errc::EmptyZipFile, "Zip file name is empty", ERROR_LOCATION);

   bool isDir = path.isDirectory();
   FilePath folderPath = path;
   if (!isDir)
      folderPath = path.getParent();

   // Construct the zip command
   std::ostringstream command;
   command << "cd " 
           << folderPath.getAbsolutePath()
           << " && zip -r "
           << zipFileName
           << " ./"
           << (isDir ? (includeRootFolder ? "" : "*") : path.getFilename());

   // Execute the command
   system::ProcessResult result;

   std::string output;
   Error error = system::runCommand(command.str(), system::ProcessOptions(), &result);

   if (error)
      return error;

   if (result.exitStatus != 0)
   {
      return zipError(
         errc::errc_t(result.exitStatus),
         "Failed to create zip file for folder '" + path.getAbsolutePath() + "': " + result.stdErr,
         ERROR_LOCATION);
   }

   if (!result.stdErr.empty())
   {
      LOG_DEBUG_MESSAGE("Non-empty stdErr from zip command for file '" +
                        path.getAbsolutePath() + "': " + result.stdErr);
   }

   return Success();
#endif

   return systemError(
      ENOTSUP,
      "Zip compression is not supported on this platform",
      ERROR_LOCATION);
}

} // namespace zip
} // namespace core 
} // namespace rstudio 
