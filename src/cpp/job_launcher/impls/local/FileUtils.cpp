/*
 * FileUtils.cpp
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

#include "FileUtils.hpp"

#include <core/FileSerializer.hpp>
#include <shared_core/SafeConvert.hpp>
#include <core/system/FileMode.hpp>
#include <core/system/PosixUser.hpp>

#include <impls/ProcessSpawning.hpp>

#include <launcher/Util.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

using namespace core;
using namespace core::system;

FileUtils::FileUtils(const std::string& hostname,
                     const FilePath& scratchPath,
                     bool saveUnspecifiedOutput) :
   hostname_(hostname),
   scratchPath_(scratchPath),
   saveUnspecifiedOutput_(saveUnspecifiedOutput)
{
   // each host contains its own jobs directory so plugins in a load-balanced environment
   // do not step on each other's toes
   rootJobsPath_ = scratchPath_.completeChildPath("jobs");
   jobsPath_ = rootJobsPath_.completeChildPath(hostname);

   outputPath_ = scratchPath_.completeChildPath("output");
}

Error FileUtils::init()
{
   Error error = createJobDirectories();
   if (error)
      return error;

   error = createOutputDirectory();
   if (error)
      return error;

   return Success();
}

Error FileUtils::createJobDirectories()
{
   // ensure job paths exist
   Error error = rootJobsPath_.ensureDirectory();
   if (error)
      return error;

   error = jobsPath_.ensureDirectory();
   if (error)
      return error;

   // change job paths file permissions so that only the current user has access
   // this will prevent other users of the system from peeking/modifying others' jobs
   error = core::system::changeFileMode(rootJobsPath_, core::system::UserReadWriteExecuteMode);
   if (error)
      return error;

   error = core::system::changeFileMode(jobsPath_, core::system::UserReadWriteExecuteMode);
   if (error)
      return error;

   return Success();
}

Error FileUtils::createOutputDirectory()
{
   // ensure path exists
   Error error = outputPath_.ensureDirectory();
   if (error)
      return error;

   // change its file permissions so that everyone has full access
   // this will allow users to create their own output directories, but keep their output
   // hidden from other users
   error = core::system::changeFileMode(outputPath_, core::system::EveryoneReadWriteExecuteMode);
   if (error)
      return error;

   return Success();
}

FilePath FileUtils::getUserOutputDirectory(const std::string &username)
{
   return outputPath_.completePath(username);
}

Error FileUtils::ensureUserOutputDirectory(const std::string& username)
{
   FilePath userOutputPath = getUserOutputDirectory(username);
   if (userOutputPath.exists())
      return Success();

   // spawn a process impersonating the user to create the directory
   ProcessResult result;
   Error error = process_spawning::runCommand("mkdir " + userOutputPath.getAbsolutePath() +
                                              " && chmod 700 " + userOutputPath.getAbsolutePath(),
                                              username, &result);

   if (error)
   {
      LOG_ERROR_MESSAGE("Could not create output directory " + userOutputPath.getAbsolutePath() +
                        " for user " + username);
      return error;
   }

   if (result.exitStatus != 0)
   {
      LOG_ERROR_MESSAGE("Creating output directory " + userOutputPath.getAbsolutePath() +
                        " for user " + username + " exited with non-zero code " +
                        safe_convert::numberToString(result.exitStatus));

      util::debugLog([&]() { return "Create directory stdout: " + result.stdOut + "\n "
                                    "Create directory stderr: " + result.stdErr; });
   }

   // check if the directory exists - if it does, we'll consider this a success
   if (!userOutputPath.exists())
   {
      return systemError(boost::system::errc::no_such_file_or_directory,
                         "Could not create output directory " + userOutputPath.getAbsolutePath() +
                         " for user " + username, ERROR_LOCATION);
   }

   return Success();
}

FilePath FileUtils::getJobFilePath(JobPtr pJob) const
{
   std::string filename = pJob->id + ".job";
   return jobsPath_.completeChildPath(filename);
}

FilePath FileUtils::getJobOutputPath(const std::string& user, const std::string& jobId,
                                     const std::string& outputPath, const std::string& suffix)
{
   // note: default output paths are only returned if we are configured to save unspecified output
   if (!outputPath.empty())
      return FilePath(outputPath);
   else if (saveUnspecifiedOutput_)
   {
      Error error = ensureUserOutputDirectory(user);
      if (error)
      {
         LOG_ERROR(error);
         return FilePath();
      }
      else
         return getUserOutputDirectory(user).completeChildPath(jobId + "." + suffix);
   }
   else
      return FilePath();
}

boost::array<FilePath, 2> FileUtils::getJobOutputPaths(JobPtr pJob)
{
   boost::array<FilePath, 2> outputPaths;
   outputPaths[0] = getJobOutputPath(pJob->user, pJob->id, pJob->stdoutFile, "stdout");
   outputPaths[1] = getJobOutputPath(pJob->user, pJob->id, pJob->stderrFile, "stderr");

   return outputPaths;
}

void FileUtils::writeJobToFile(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob)
{
   // assert that job lock is held - the job lock MUST be acquired before calling this method
   // otherwise, the job could be edited in-memory while attempting to be stored
   BOOST_ASSERT(jobLock.owns_lock());

   // only persist the job if it was created on this host
   // otherwise, we will let the other host handle all persistence for its own jobs
   if (pJob->host != hostname_)
      return;

   std::string jsonContents = pJob->toJson().write();

   Error error = core::writeStringToFile(getJobFilePath(pJob),
                                         jsonContents,
                                         string_utils::LineEndingPosix);
   if (error)
      LOG_ERROR(error);
}

void FileUtils::deleteJobFiles(const boost::unique_lock<boost::mutex> &jobLock, JobPtr pJob)
{
   // assert that job lock is held - the job lock MUST be acquired before calling this method
   // otherwise, the job could be edited in-memory while attempting to determine which files to delete
   BOOST_ASSERT(jobLock.owns_lock());

   // only delete the job files if the job was created on this host
   // otherwise, we will let the other host clean up its own jobs
   if (pJob->host != hostname_)
   {
      util::debugLog([&]() { return "Not deleting job files for job " +
                                     pJob->id + " owned by host " + pJob->host; });
      return;
   }

   util::debugLog([&]() { return "Deleting job files for job: " + pJob->id; });

   FilePath jobFile(getJobFilePath(pJob));
   Error error = jobFile.removeIfExists();
   if (error)
      LOG_ERROR(error);

   boost::array<FilePath, 2> outputPaths = getJobOutputPaths(pJob);

   deleteJobOutputFile(pJob->user, FilePath(outputPaths[0]));
   deleteJobOutputFile(pJob->user, FilePath(outputPaths[1]));
}

void FileUtils::deleteJobOutputFile(const std::string& user, const FilePath& outputFile)
{
   // only delete output files if they were automatically created by us
   // this only happens if the configuration setting is enabled and the job creator
   // does not specify output paths
   // we can determine this is the case because the output will be stored underneath our output path
   if (!outputFile.isEmpty())
   {
      if (outputFile.isWithin(outputPath_))
      {
         util::debugLog([&]() { return "Deleting job file: " + outputFile.getAbsolutePath(); });

         // spawn a process impersonating the user to remove the file
         ProcessResult result;
         Error error = process_spawning::runCommand("rm -f " + outputFile.getAbsolutePath(),
                                                    user, &result);
         if (error)
         {
            LOG_ERROR_MESSAGE("Could not delete output file " + outputFile.getAbsolutePath());
            LOG_ERROR(error);
            return;
         }

         if (result.exitStatus != 0)
         {
            LOG_ERROR_MESSAGE("Deleting output file " + outputFile.getAbsolutePath() +
                              " exited with non-zero code " +
                              safe_convert::numberToString(result.exitStatus));

            util::debugLog([&]() { return "Delete output file stdout: " + result.stdOut + "\n "
                                          "Delete output file stderr: " + result.stdErr; });
         }

         // check if the file exists - if it does, we'll consider it an error
         if (outputFile.exists())
         {
            LOG_ERROR(systemError(boost::system::errc::permission_denied,
                                  "Could not delete output file " + outputFile.getAbsolutePath(),
                                  ERROR_LOCATION));
         }
      }
   }
}

Error FileUtils::loadJobFromFile(const FilePath& file, JobPtr* pJob)
{
   // read the file contents from disk
   std::string jobJson;
   Error error = core::readStringFromFile(file, &jobJson, string_utils::LineEndingPosix);
   if (error)
      return error;

   // deserialize the job from json to in-memory object
   json::Value jobObject;
   if (jobObject.parse(jobJson) || !jobObject.isObject())
   {
      return systemError(boost::system::errc::protocol_error,
                         "Could not deserialize job json for file " + file.getAbsolutePath(),
                         ERROR_LOCATION);
   }

   error = Job::fromJson(jobObject.getObject(), pJob);
   if (error)
      return error;

   return Success();
}

Error FileUtils::loadJobsFromFile(std::vector<JobPtr>* pJobs)
{
   LOG_INFO_MESSAGE("Loading jobs from file...");

   // iterate over our jobs only, ignoring the other directories
   // for other hosts (as that state is communicated via network as NFS is too expensive)
   std::vector<FilePath> files;
   Error error = jobsPath_.getChildren(files);
   if (error)
      return error;

   for (const FilePath& file : files)
   {
      // only look at *.job files
      if (file.getAbsolutePath().find(".job") == std::string::npos)
         continue;

      JobPtr pJob;
      error = loadJobFromFile(file, &pJob);
      if (error)
      {
         // if we cannot load the job, we will just skip it and continue
         // attempting to load the others
         LOG_ERROR(error);
         continue;
      }

      pJobs->push_back(pJob);
   }

   LOG_INFO_MESSAGE("Loaded " + safe_convert::numberToString(pJobs->size()) + " jobs from file");

   return Success();
}

Error FileUtils::readIpAddressesFromFile(const FilePath& file,
                                         std::list<std::string>* pOutAddresses)
{
   std::string contents;
   Error error = readStringFromFile(file, &contents);
   if (error)
      return error;

   // parse contents as json array
   json::Value value;
   error = value.parse(contents);
   if (error)
      return Error(error.getName(), error.getCode(), "Failed to parse IP addresses.", error, ERROR_LOCATION);

   if (!value.isArray())
      return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

   // read IP addresses from json array into vecctor
   std::vector<std::string> addresses;
   json::Array array = value.getArray();
   if (!array.toVectorString(addresses))
      return Error(json::errc::ParamTypeMismatch, ERROR_LOCATION);

   // copy the vector to the list
   std::copy(addresses.begin(), addresses.end(), std::back_inserter(*pOutAddresses));
   return Success();
}

Error FileUtils::writeIpAddressesFile(const std::list<std::string>& ipAddresses)
{
   FilePath addrsFile = jobsPath_.completeChildPath("addrs");

   std::vector<std::string> addresses;

   // copy list to vector
   std::copy(ipAddresses.begin(), ipAddresses.end(), std::back_inserter(addresses));

   // convert to json
   json::Array addrsArray = json::toJsonArray(addresses);
   std::string fileContents = addrsArray.write();

   return writeStringToFile(addrsFile, fileContents);
}

Error FileUtils::removeIpAddressesFile()
{
   FilePath addrsFile = jobsPath_.completeChildPath("addrs");
   return addrsFile.removeIfExists();
}

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
