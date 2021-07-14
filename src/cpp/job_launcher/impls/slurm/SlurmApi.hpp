/*
* SlurmApi.hpp
*
* Copyright (C) 2021 by RStudio, PBC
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

#ifndef LAUNCHER_IMPLS_SLURM_SLURM_API_HPP
#define LAUNCHER_IMPLS_SLURM_SLURM_API_HPP

#include <map>
#include <string>

#include <boost/asio/io_service.hpp>
#include <boost/date_time/local_time/local_time_types.hpp>
#include <boost/enable_shared_from_this.hpp>
#include <boost/function.hpp>
#include <boost/weak_ptr.hpp>

#include <shared_core/Error.hpp>
#include <core/system/PosixProcess.hpp>

#include <impls/Job.hpp>

#include "SlurmTimeZone.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

// Forward declarations:
struct SlurmCommand;
struct SlurmMetric;

// Typedefs:
typedef std::map<std::string, std::string> ControlResp;

typedef ControlResp JobDesc;
typedef ControlResp NodeDesc;

typedef std::map<std::string, JobDesc> JobList;
typedef std::map<std::string, NodeDesc> NodeList;

typedef boost::function<void(core::Error error)> ControlResponseHandler;
typedef boost::function<void(const std::vector<std::string>& addresses, core::Error error)> GetNodeHandler;
typedef boost::function<void(const JobDesc& job, core::Error error)> GetJobHandler;
typedef boost::function<void(const JobList& jobs, core::Error error)> GetJobsHandler;
typedef boost::function<void(const SlurmMetric& metrics, core::Error error)> GetMetricsHandler;
typedef boost::function<void(const std::vector<std::string>& partitions, core::Error error)> GetPartitionsHandler;
typedef boost::function<void(core::Error error)> SubmitJobHandler;
typedef boost::shared_ptr<bool> StopStreamFlag;

class SlurmApi : public boost::enable_shared_from_this<SlurmApi>
{
public:
   SlurmApi(const SlurmTimeZonePtr& slurmTz,
            boost::asio::io_service& ioService,
            core::system::AsioProcessSupervisor& supervisor) :
      slurmTz_(slurmTz),
      ioService_(ioService),
      supervisor_(supervisor) { };

   boost::asio::io_service& ioService() { return ioService_; }

   void checkVersion();

   void cancelJob(const std::string& id,
                  const std::string& username,
                  const ControlResponseHandler& onResult);

   void suspendJob(const std::string& id,
                   const ControlResponseHandler& onResult);

   void resumeJob(const std::string& id,
                  const ControlResponseHandler& onResult);

   void stopJob(const std::string& id,
                const std::string& username,
                const ControlResponseHandler& onResult);

   void killJob(const std::string& id,
                const std::string& username,
                const ControlResponseHandler& onResult);

   core::Error getMetrics(const std::string& id,
                          const std::string& username,
                          const GetMetricsHandler& onResult);

   core::Error getNodes(const JobPtr& pJob,
                        const GetNodeHandler& onResult);

   core::Error getJob(const std::string& id,
                      const std::string& username,
                      const GetJobHandler& onResult);

   core::Error getJobsSync(const std::string& username, JobList* pJobs);

   core::Error getPartitions(const std::string& username,
                             const GetPartitionsHandler& onResult);

   core::Error removeJob(JobPtr pJob);

   core::Error streamJobs(const std::string& username,
                          const GetJobsHandler& onJobsChunk,
                          StopStreamFlag cancelFlag,
                          boost::shared_ptr<boost::mutex> flagMutex);

   core::Error submitJob(JobPtr pJob,
                         const std::string& username,
                         const SubmitJobHandler& onSubmit);

   static core::Error readJobMetadata(const std::string& username,
                                      const core::FilePath& outputFile,
                                      std::string* pEncodedJobMetadata);

private:
   typedef boost::shared_ptr<SlurmApi> SharedThis;
   typedef boost::function<void(const std::string& result, core::Error error)> CommandResultHandler;

   SlurmTimeZonePtr slurmTz_;
   boost::asio::io_service& ioService_;
   core::system::AsioProcessSupervisor& supervisor_;

   boost::shared_ptr<boost::asio::deadline_timer> jobStreamTimer_;

   void doCancelJob(const std::string& id,
                    const std::string& username,
                    const ControlResponseHandler& onResult,
                    const std::string& stateFilter = "");

   core::Error getJobSummary(
      const std::string& username,
      const GetJobsHandler& onResult);

   core::Error getJobSummary(
      const std::string& id,
      const std::string& username,
      const GetJobsHandler& onResult);

   core::Error getJobSummary(
      const std::string& id,
      const std::string& username,
      bool shortFormat,
      const GetJobsHandler& onResult,
      bool logSpawn = true);

   core::Error getJobSummarySync(
      const std::string& username,
      JobList* pJobSummaries);

   core::Error getJobSummarySync(
      const std::string& id,
      const std::string& username,
      JobList* pJobSummaries);

   core::Error getJobSummarySync(
      const std::string& id,
      const std::string& username,
      bool shortFormat,
      JobList* pJobSummaries);

   core::Error doExecCmd(const SlurmCommand& command,
                         const std::string& username,
                         const CommandResultHandler& onResult);

   core::Error doExecCmd(const SlurmCommand& command,
                         const std::string& username,
                         const std::vector<std::pair<std::string, std::string> >& environment,
                         const CommandResultHandler& onResult,
                         bool logSpawn = true);

   static void onStreamJobsCallback(const boost::weak_ptr<SlurmApi>& instance,
                             const boost::system::error_code& ec,
                             const std::string& username,
                             const GetJobsHandler& onChunk,
                             const boost::weak_ptr<bool>& cancelFlag,
                             const boost::weak_ptr<boost::mutex> flagMutex);
};

typedef boost::shared_ptr<SlurmApi> SlurmApiPtr;

// NodeDesc Field constants
struct NodeField
{
   static const std::string Host;
   static const std::string Address;
};

// JobDesc Field constants.
struct JobField
{
   static const std::string Arguments; // This is not in the slurm job itself, but will be encoded in the job name.
   static const std::string Command; // This will be replaced by what is encoded in the job name (or empty string if an exe was encoded instead).
   static const std::string Comment;
   static const std::string Constraints;
   static const std::string EligibleTime;
   static const std::string EndTime;
   static const std::string ErrorFile;
   static const std::string Exe; // This is not in the slurm job itself, but may be encoded in the job name.
   static const std::string ExitCode;
   static const std::string ExtraResources;
   static const std::string Id;
   static const std::string Input;
   static const std::string LastCheckTime;
   static const std::string Name;
   static const std::string NodeList;
   static const std::string OutputFile;
   static const std::string Partition;
   static const std::string Reason;
   static const std::string Resources;
   static const std::string StartTime;
   static const std::string State;
   static const std::string SubmitTime;
   static const std::string Tags; // This is not in the slurm job itself, but will be encoded in the job name.
   static const std::string User;
   static const std::string WorkingDir;
};

// Job States
class JobState
{
public:
   static core::Error toJobStatus(const JobDesc& slurmJobDesc, JobPtr pJob);
   static core::Error toJobStatus(const JobDesc& slurmJobDesc,
                                  std::string* pJobState,
                                  std::string* pJobStateMessage);

private:
   static const std::map<std::string, std::string> stateMap_;
   static const std::map<std::string, std::string> stateMessageMap_;
};

struct SlurmMetric
{
   std::string cpuTime;
   std::string virtualMemory;
   std::string residentMemory;
};


} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
