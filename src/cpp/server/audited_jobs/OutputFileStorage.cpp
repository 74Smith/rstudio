/*
 * OutputFileStorage.cpp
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

#include <core/FileSerializer.hpp>

#include <server/ServerOptions.hpp>

#include "OutputFileStorage.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace audited_jobs {

OutputFileStorage::OutputFileStorage(std::string owner)
   : owner_(std::move(owner))
{
}

core::Result<std::string> OutputFileStorage::getJobOutput(const std::string& jobId,
                                                          const std::string name,
                                                          const std::string uri) const
{
   FilePath outputPath = FilePath(uri).completePath(name);
   if (!outputPath.exists())
      return core::Unexpected(
          systemError(boost::system::errc::no_such_file_or_directory,
                      "Job output does not exist: " + outputPath.getAbsolutePath(),
                      ERROR_LOCATION));

   std::string output;
   Error error = readStringFromFile(outputPath, &output);
   if (error)
      return core::Unexpected(
          systemError(boost::system::errc::io_error,
                      "Failed to read job output: " + outputPath.getAbsolutePath(),
                      ERROR_LOCATION));

   return output;
}

core::Error OutputFileStorage::storeJobOutput(const std::string& jobId,
                                              const std::string& name,
                                              const std::string& uri,
                                              const std::string& output) const
{
   FilePath outputPath = FilePath(uri).completePath(name);
   if (outputPath.exists())
      return systemError(boost::system::errc::file_exists,
                         "Job output already exists: " + outputPath.getAbsolutePath(),
                         ERROR_LOCATION);

   Error error = writeStringToFile(outputPath, output);
   if (error)
      return systemError(boost::system::errc::io_error,
                         "Failed to write job output: " + outputPath.getAbsolutePath(),
                         error,
                         ERROR_LOCATION);

   // Change ownership to the specified owner, which should be a valid POSIX username
   system::User user;
   error = system::User::getUserFromIdentifier(owner_, user);
   if (error)
   {
      error.addProperty("description",
                        "Could not change owner for job output file " +
                           outputPath.getAbsolutePath() + 
                           ": Failed to get user with username " + owner_);
      return error;
   }
   error = outputPath.changeOwnership(user, true);
   if (error)
   {
      error.addProperty("description",
                        "Could not change owner for job output file " +
                           outputPath.getAbsolutePath() + " to user:" + owner_);
      return error;
   }

   // The file should only be accessible by the owner
   error = outputPath.changeFileMode(core::FileMode::USER_READ_WRITE);
   if (error)
   {
      error.addProperty("description",
                        "Could not change permissions for job output file " +
                           outputPath.getAbsolutePath());
      return error;
   }

   return Success();
}

} // namespace audited_jobs
} // namespace server
} // namespace rstudio
