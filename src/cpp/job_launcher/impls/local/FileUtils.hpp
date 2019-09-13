/*
 * FileUtils.hpp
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

#ifndef LAUNCHER_IMPLS_LOCAL_FILE_UTILS_HPP
#define LAUNCHER_IMPLS_LOCAL_FILE_UTILS_HPP

#include <boost/array.hpp>

#include <core/Error.hpp>
#include <core/FilePath.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

class FileUtils : public boost::noncopyable
{
public:
   FileUtils(const std::string& hostname,
             const core::FilePath& scratchPath,
             bool saveUnspecifiedOutput);

   core::Error init();

   core::Error loadJobFromFile(const core::FilePath& file, JobPtr* pJob);
   core::Error loadJobsFromFile(std::vector<JobPtr>* pJobs);
   core::FilePath getJobFilePath(JobPtr pJob) const;
   core::FilePath getJobOutputPath(const std::string& user, const std::string& jobId,
                                   const std::string& outputPath, const std::string& suffix);
   boost::array<core::FilePath, 2> getJobOutputPaths(JobPtr pJob);
   void writeJobToFile(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob);
   void deleteJobFiles(const boost::unique_lock<boost::mutex>& jobLock, JobPtr pJob);
   void deleteJobOutputFile(const std::string& user, const core::FilePath& outputFile);

   core::Error readCommandFromFile(const core::FilePath& file,
                                   std::string* pJobId,
                                   int* pJobCommand);

   core::Error writeCommandFile(const std::string& host,
                                const std::string& jobId,
                                int jobCommand);

   core::Error readIpAddressesFromFile(const core::FilePath& file,
                                       std::vector<std::string>* pOutAddresses);

   core::Error writeIpAddressesFile(const std::vector<std::string>& ipAddresses);

   core::FilePath rootJobsPath() const { return rootJobsPath_; }
   core::FilePath rootCommandsPath() const { return rootCommandsPath_; }
   core::FilePath commandsPath() const { return commandsPath_; }

private:
   core::Error createJobDirectories();
   core::Error createCommandDirectories();
   core::Error createOutputDirectory();
   core::Error ensureUserOutputDirectory(const std::string& username);
   core::FilePath getUserOutputDirectory(const std::string& username);

   std::string hostname_;
   core::FilePath scratchPath_;
   bool saveUnspecifiedOutput_;
   core::FilePath rootJobsPath_;
   core::FilePath jobsPath_;
   core::FilePath rootCommandsPath_;
   core::FilePath commandsPath_;
   core::FilePath outputPath_;

};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_LOCAL_FILE_UTILS_HPP
