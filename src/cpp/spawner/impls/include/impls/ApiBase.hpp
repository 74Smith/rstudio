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

#ifndef SPAWNER_IMPLS_API_BASE_HPP
#define SPAWNER_IMPLS_API_BASE_HPP

#include <atomic>

#include <core/Error.hpp>
#include <core/json/JsonRpc.hpp>

#include <impls/FrameworkCommunicator.hpp>
#include <impls/Job.hpp>
#include <spawner/plugins/PluginRequest.hpp>

namespace rstudio {
namespace spawner {
namespace impls {

using namespace plugins;

class ApiBase
{
public:
    ApiBase(boost::shared_ptr<IFrameworkCommunicator> comms) :
        comms_(comms), responseId_(0) {}

    virtual ~ApiBase() {}

   // gets the api ready to receive requests from the communicator
   // caller must ensure communicator is started afterwards
   virtual core::Error init();

   uint64_t nextResponseId() { return responseId_.fetch_add(1) + 1; }

   // framework message handling functions - called by framework communicator
   // when messages are received
   //
   // performs validation and data formatting then calls pure virtual base overloads
   // to perform the actual implementation
   virtual void handleGetClusterInfo(boost::shared_ptr<ClusterInfoRequest> request);
   virtual void handleSubmitJob(boost::shared_ptr<SubmitJobRequest> request);
   virtual void handleGetJobState(boost::shared_ptr<JobStateRequest> request);
   virtual void handleGetJobStatus(boost::shared_ptr<JobStatusRequest> request);
   virtual void handleControlJob(boost::shared_ptr<JobControlRequest> request);
   virtual void handleGetJobOutput(boost::shared_ptr<JobOutputRequest> request);
   virtual void handleGetJobResourceUtilization(boost::shared_ptr<JobResourceUtilizationRequest> request);
   virtual void handleGetJobNetwork(boost::shared_ptr<JobNetworkRequest> request);

protected:
   // virtual base overloads which perform actual implementation
   virtual void getClusterInfo(uint64_t requestId);

   virtual void submitJob(uint64_t requestId,
                          JobPtr pJob);

   virtual void getJobState(uint64_t requestId,
                            const std::string& user,
                            const std::string& jobId,
                            const boost::posix_time::ptime& startTime,
                            const boost::posix_time::ptime& endTime,
                            const boost::optional<std::string>& optionalStatus,
                            const boost::optional<std::vector<std::string> >& optionalTags);

   virtual void startJobStatusStream(uint64_t requestId,
                                     const std::string& username,
                                     const std::string& jobId);

   virtual void cancelJobStatusStream(uint64_t requestId,
                                      const std::string& jobId);

   virtual void controlJob(uint64_t requestId,
                           const std::string& username,
                           const std::string& jobId,
                           int operation);

   virtual void startJobOutputStream(uint64_t requestId,
                                     const std::string& username,
                                     const std::string& jobId,
                                     int outputType);

   virtual void cancelJobOutputStream(uint64_t requestId,
                                      const std::string& jobId);

   virtual void startJobResourceUtilizationStream(uint64_t requestId,
                                                  const std::string& username,
                                                  const std::string& jobId);

   virtual void cancelJobResourceUtilizationStream(uint64_t requestId,
                                                   const std::string& jobId);

   virtual void getJobNetwork(uint64_t requestId,
                              const std::string& username,
                              const std::string& jobId);

   template <typename T>
   void cancelStream(uint64_t requestId,
                     const std::string& jobId,
                     const std::string& streamKey,
                     boost::shared_mutex& streamMutex,
                     std::map<std::string, boost::shared_ptr<T>>& streamMap)
   {
      boost::shared_lock<boost::shared_mutex> lock(streamMutex);
      const auto iter = streamMap.find(streamKey);
      lock.unlock();

      if (iter == streamMap.end())
         return; // no stream active - do nothing

      // remove this request id from the stream
      // once the amount of streams listeners goes to 0, our cleanup callback will be invoked
      // so we can free the stream object
      bool empty = iter->second->removeRequestId(requestId);
      if (empty)
      {
         // no one is subscribed to the stream anymore - free it
         logStreamFree<T>(jobId);

         boost::unique_lock<boost::shared_mutex> uniqueLock(streamMutex);
         streamMap.erase(streamKey);
      }
   }

   template <typename T>
   void logStreamFree(const std::string& jobId);

   // error helpers
   void sendJobNotRunningError(uint64_t requestId);
   void sendJobOutputNotFoundError(uint64_t requestId);

private:
   boost::shared_ptr<IFrameworkCommunicator> comms_;
   std::atomic<uint64_t> responseId_;
};

} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_API_BASE_HPP
