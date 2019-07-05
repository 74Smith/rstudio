/*
 * ApiBase.hpp
 *
 * Copyright (C) 2018 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_API_BASE_HPP
#define LAUNCHER_IMPLS_API_BASE_HPP

#include <atomic>

#include <core/Error.hpp>
#include <core/json/RapidJsonRpc.hpp>
#include <core/system/PosixGroup.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <impls/Job.hpp>
#include <impls/JobRepository.hpp>
#include <impls/JobStatusNotifier.hpp>
#include <impls/JobStatusStream.hpp>
#include <impls/OutputStream.hpp>
#include <impls/ResourceUtilizationStream.hpp>

#include <launcher/plugins/PluginRequest.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace plugins;
namespace json = core::rapid_json;

class ApiBase : public boost::enable_shared_from_this<ApiBase>
{
public:
    ApiBase(boost::shared_ptr<IFrameworkCommunicator> comms) :
        comms_(comms), responseId_(0) {}

    virtual ~ApiBase() {}

   // gets the api ready to receive requests from the communicator
   // caller must ensure communicator is started afterwards
   virtual core::Error init();

   uint64_t nextResponseId() { return responseId_.fetch_add(1); }

   // framework message handling functions - called by framework communicator
   // when messages are received
   //
   // performs validation and data formatting then calls virtual base overloads
   // to perform the actual implementation
   void handleVersionRequest(boost::shared_ptr<VersionRequest> request);
   void handleBootstrapRequest(boost::shared_ptr<BootstrapRequest> request);
   void handleGetClusterInfo(boost::shared_ptr<ClusterInfoRequest> request);
   void handleSubmitJob(boost::shared_ptr<SubmitJobRequest> request);
   void handleGetJobState(boost::shared_ptr<JobStateRequest> request);
   void handleGetJobStatus(boost::shared_ptr<JobStatusRequest> request);
   void handleControlJob(boost::shared_ptr<JobControlRequest> request);
   void handleGetJobOutput(boost::shared_ptr<JobOutputRequest> request);
   void handleGetJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request);
   void handleGetJobNetwork(boost::shared_ptr<JobNetworkRequest> request);

protected:
   JobStatusNotifierPtr notifier_;
   boost::shared_ptr<JobStatusStream> jobStatusStream_;

   virtual JobStatusNotifierPtr createJobStatusNotifier() = 0;

   JobRepositoryPtr jobRepository_;
   virtual JobRepositoryPtr createJobRepository() = 0;

   // virtual base overloads which perform actual implementation
   virtual void onBootstrapRequest(uint64_t requestId);

   virtual void getClusterInfo(uint64_t requestId,
                               const std::string& username);

   virtual void submitJob(uint64_t requestId,
                          const std::string& username,
                          JobPtr pJob);

   virtual boost::shared_ptr<ResourceUtilizationStream>
   createJobResourceUtilizationStream(uint64_t requestId,
                                      const JobPtr& pJob);

   virtual boost::shared_ptr<OutputStream>
   createJobOutputStream(uint64_t requestId,
                         int outputStream,
                         const JobPtr& pJob);

   virtual void controlJob(uint64_t requestId,
                           int operation,
                           const JobPtr& pJob);

   virtual void getJobNetwork(uint64_t requestId,
                              const JobPtr& pJob);

   template <typename T>
   void cancelStream(uint64_t requestId,
                     const std::string& jobId,
                     const std::string& streamKey,
                     boost::shared_mutex& streamMutex,
                     std::map<std::string, boost::shared_ptr<T>>& streamMap,
                     bool complete = false)
   {
      boost::shared_lock<boost::shared_mutex> lock(streamMutex);

      const auto iter = streamMap.find(streamKey);
      if (iter == streamMap.end())
         return; // no stream active - do nothing

      // bind the shared pointer to a variable - if we do not do this
      // then the share count will not be incremented, and a separate thread could
      // destroy the shared pointer before we could use it, resulting in accessing
      // freed memory
      boost::shared_ptr<T> stream = iter->second;

      lock.unlock();

      // remove this request id from the stream
      // once the amount of streams listeners goes to 0, our cleanup callback will be invoked
      // so we can free the stream object
      bool empty = complete;
      if (!complete)
         empty = stream->removeRequestId(requestId);

      if (empty)
      {
         // no one is subscribed to the stream anymore - free it
         if (!complete)
            logStreamFree<T>(jobId);

         boost::unique_lock<boost::shared_mutex> uniqueLock(streamMutex);
         streamMap.erase(streamKey);
      }
   }

   static void onResourceDataCallback(const boost::weak_ptr<ApiBase>& weak,
                                      uint64_t requestId,
                                      const std::string& jobId,
                                      const std::vector<plugins::StreamSequence>& sequences,
                                      json::Object& object, bool complete);

   void onResourceData(uint64_t requestId, const std::string& jobId,
                       const std::vector<plugins::StreamSequence>&sequences,
                       json::Object& object, bool complete);

   static void onOutputDataCallback(boost::weak_ptr<ApiBase> weak,
                                    uint64_t requestId,
                                    const std::string& jobId,
                                    json::Object& outputObj,
                                    bool complete);

   void onOutputData(uint64_t requestId,
                     const std::string& jobId,
                     json::Object& outputObj,
                     bool complete);

   static void onOutputErrorCallback(boost::weak_ptr<ApiBase> weak,
                                     uint64_t requestId,
                                     const std::string& jobId);

   static void onJobStatusDataCallback(const boost::weak_ptr<ApiBase>& weak,
                                       const std::vector<plugins::StreamSequence>& sequences,
                                       json::Object& object);

   void onJobStatusData(const std::vector<plugins::StreamSequence>&sequences,
                        json::Object& object);

   template <typename T>
   void logStreamFree(const std::string& jobId);


   bool getUserGroups(uint64_t requestId,
                      const std::string& username,
                      std::vector<core::system::group::Group>* pGroups);

   // error helpers
   void sendJobNotRunningError(uint64_t requestId);
   void sendJobOutputNotFoundError(uint64_t requestId);

   bool validateLimit(uint64_t requestId,
                      double limit,
                      const std::string& requestedLimit,
                      const std::string& limitName);

private:
   boost::shared_ptr<IFrameworkCommunicator> comms_;
   std::atomic<uint64_t> responseId_;

   typedef std::map<std::string, boost::shared_ptr<OutputStream> > OutputStreamMap;
   OutputStreamMap outputStreams_;
   std::map<std::string, JobStatusNotifier::SubscriptionHandle> outputStreamHandles_;
   boost::shared_mutex outputStreamsMutex_;

   typedef std::map<std::string, boost::shared_ptr<ResourceUtilizationStream> > ResourceUtilizationStreamMap;
   ResourceUtilizationStreamMap resourceStreams_;
   boost::shared_mutex resourceStreamsMutex_;

   template <typename T>
   std::string getStreamKey(uint64_t requestId, const std::string& jobId);

   void startJobStatusStream(uint64_t requestId,
                            const std::string& username,
                             const std::string& jobId);

   void cancelJobStatusStream(uint64_t requestId,
                              const std::string& jobId);

   bool getJob(uint64_t requestId,
               const std::string& jobId,
               const std::string& user,
               JobPtr* ppJob);
};

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_API_BASE_HPP
