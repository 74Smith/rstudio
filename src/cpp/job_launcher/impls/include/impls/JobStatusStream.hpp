/*
 * JobStatusStream.hpp
 *
 * Copyright (C) 2017-18-18 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_JOB_STATUS_STREAM_HPP
#define LAUNCHER_IMPLS_JOB_STATUS_STREAM_HPP

#include <atomic>
#include <map>
#include <set>

#include <boost/function.hpp>
#include <boost/thread/shared_mutex.hpp>

#include <core/Error.hpp>
#include <core/json/RapidJsonRpc.hpp>

#include <impls/Job.hpp>
#include <impls/JobRepository.hpp>
#include <launcher/plugins/PluginResponse.hpp>

#include "JobStatusNotifier.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {

namespace json = core::rapid_json;

typedef boost::function<void(const std::vector<plugins::StreamSequence>&,
                             json::Object& object)> OnJobStatusStreamDataFunc;

class JobStatusStream : public boost::enable_shared_from_this<JobStatusStream>
{
public:
   JobStatusStream(const JobRepositoryPtr& jobRepository,
                   const boost::shared_ptr<JobStatusNotifier>& notifier,
                   OnJobStatusStreamDataFunc onData);

   void initialize();
   void addRequestId(uint64_t requestId, const std::string& user, const std::string& jobId);
   void removeRequestId(uint64_t requestId);

private:
   JobRepositoryPtr repository_;
   boost::shared_ptr<JobStatusNotifier> notifier_;
   OnJobStatusStreamDataFunc onData_;

   typedef std::atomic<uint64_t> SeqId;
   typedef std::map<uint64_t, SeqId> SequenceMap;
   SequenceMap sequences_;

   typedef std::set<uint64_t> SubscriberList;
   typedef std::map<std::string, SubscriberList> JobSubscribersMap;
   typedef std::map<uint64_t, std::string> RequestJobIdMap;
   typedef std::map<uint64_t, std::string> SubscribeAllUsersMap;

   SubscriberList subscribeAllListeners_;
   JobSubscribersMap subscribeJobListeners_;
   RequestJobIdMap jobListenersReverseLookup_;
   SubscribeAllUsersMap subscribeAllUsers_;

   JobStatusNotifier::SubscriptionHandle handle_;

   boost::shared_mutex mutex_;

   static void onJobStatusCallback(boost::weak_ptr<JobStatusStream> weakPtr, JobPtr job);
   void onJobStatus(JobPtr job);
   bool getSubscribeAllUser(const boost::shared_lock<boost::shared_mutex>& lock,
                            uint64_t requestId, std::string* pUser);
   bool getSequence(uint64_t requestId, plugins::StreamSequence* pSequence);

   void sendInitialJobStates(uint64_t requestId,
                             const std::string& username);
   void sendInitialJobState(uint64_t requestId,
                            const std::string& username,
                            const std::string& jobId);
   void sendInitialJobState(uint64_t requestId,
                            const JobPtr& pJob);

   void getJobStatusJson(const JobPtr& pJob,
                         json::Object* pJson);
};

} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_JOB_STATUS_STREAM_HPP
