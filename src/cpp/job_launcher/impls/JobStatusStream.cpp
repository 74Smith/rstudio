/*
 * JobStatusStream.cpp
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

#include <core/SafeConvert.hpp>

#include <launcher/Util.hpp>
#include <impls/JobStatusStream.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {

using namespace core;
using namespace plugins;
namespace json = rapid_json;

JobStatusStream::JobStatusStream(const JobRepositoryPtr& jobRepo,
                                 const boost::shared_ptr<JobStatusNotifier>& notifier,
                                 OnJobStatusStreamDataFunc onData) :
   repository_(jobRepo), notifier_(notifier), onData_(onData)
{
}

void JobStatusStream::initialize()
{
   handle_ = notifier_->subscribeToAll(boost::bind(&JobStatusStream::onJobStatusCallback,
                                                   boost::weak_ptr<JobStatusStream>(shared_from_this()),
                                                   _1));
}

void JobStatusStream::addRequestId(uint64_t requestId, const std::string& user, const std::string& jobId)
{
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);

   // ensure we finish early if this request is already present
   if (sequences_.count(requestId) > 0)
      return;

   // construct new atomic within the map - piecewise_construct and forward_as_tuple
   // necessary to properly create an atomic within the map - this avoids all copies and moves
   // and directly creates the map's pair given the arguments passed
   sequences_.emplace(std::piecewise_construct, std::forward_as_tuple(requestId),
                      std::forward_as_tuple(1));

   if (jobId == "*")
   {
      subscribeAllUsers_.insert({requestId, user});
      subscribeAllListeners_.insert(requestId);

      // stream out the initial state of all jobs to this new connection
      sendInitialJobStates(requestId, user);
   }
   else
   {
      // check if a list of subscribers already exists for this job
      JobSubscribersMap::iterator iter = subscribeJobListeners_.find(jobId);
      if (iter == subscribeJobListeners_.end())
      {
         // no existing subscriber list exists - create a new one
         SubscriberList subscribers({requestId});
         subscribeJobListeners_.emplace(jobId, std::move(subscribers));
      }
      else
      {
         // subscriber list exists, so add to it
         SubscriberList& subscribers = iter->second;
         subscribers.insert(requestId);
      }

      // add this request id to the reverse lookup map
      // this will allow us to determine which jobId is associated with a requestId
      // which is necessary for proper cleanup when a request stream is canceled
      jobListenersReverseLookup_.insert({requestId, jobId});

      // stream out the initial state of the requested job to this new connection
      sendInitialJobState(requestId, user, jobId);
   }
}

void JobStatusStream::removeRequestId(uint64_t requestId)
{
   boost::unique_lock<boost::shared_mutex> uniqueLock(mutex_);

   sequences_.erase(requestId);

   // remove subscribe all (if it exists)
   subscribeAllUsers_.erase(requestId);
   subscribeAllListeners_.erase(requestId);

   // remove specific job id mapping (if it exists)
   RequestJobIdMap::iterator iter = jobListenersReverseLookup_.find(requestId);
   if (iter != jobListenersReverseLookup_.end())
   {
      subscribeJobListeners_.erase(iter->second);
      jobListenersReverseLookup_.erase(iter);
   }
}

void JobStatusStream::onJobStatusCallback(boost::weak_ptr<JobStatusStream> weakPtr, JobPtr job)
{
   boost::shared_ptr<JobStatusStream> instance = weakPtr.lock();
   if (instance)
   {
      instance->onJobStatus(job);
   }
}

void JobStatusStream::onJobStatus(JobPtr job)
{
   boost::unique_lock<boost::mutex> jobLock = job->lock();

   std::string jobId = job->id;

   json::Object jobObj;
   getJobStatusJson(job, &jobObj);

   jobLock.unlock();

   std::vector<StreamSequence> sequences;
   boost::shared_lock<boost::shared_mutex> lock(mutex_);

   // construct stream sequences for all "subscribe all" listeners
   for (uint64_t requestId : subscribeAllListeners_)
   {
      std::string user;
      if (getSubscribeAllUser(lock, requestId, &user))
      {
         if (job->userCanAccess(user))
         {
            StreamSequence seq;
            if (getSequence(requestId, &seq))
               sequences.push_back(seq);
         }
      }
   }

   // construct stream sequences for the listeners of just this job
   JobSubscribersMap::iterator iter = subscribeJobListeners_.find(jobId);
   if (iter != subscribeJobListeners_.end())
   {
      for (uint64_t requestId : iter->second)
      {
         StreamSequence seq;
         if (getSequence(requestId, &seq))
            sequences.push_back(seq);
      }
   }

   if (!sequences.empty())
      onData_(sequences, jobObj);
}

void JobStatusStream::getJobStatusJson(const JobPtr& pJob,
                                       json::Object* pJson)
{
   (*pJson)["id"] = pJob->id;
   (*pJson)["status"] = pJob->status;
   if (!pJob->statusMessage.empty())
      (*pJson)["statusMessage"] = pJob->statusMessage;
   (*pJson)["name"] = pJob->name;
}

void JobStatusStream::sendInitialJobStates(uint64_t requestId,
                                           const std::string& user)
{
   std::vector<JobPtr> jobs = repository_->jobs(user);

   for (const JobPtr& pJob : jobs)
   {
      sendInitialJobState(requestId, pJob);
   }
}

void JobStatusStream::sendInitialJobState(uint64_t requestId,
                                          const std::string& user,
                                          const std::string& jobId)
{
   JobPtr pJob = repository_->getJobById(jobId, user);

   if (pJob)
      sendInitialJobState(requestId, pJob);
}

void JobStatusStream::sendInitialJobState(uint64_t requestId,
                                          const JobPtr& pJob)
{
   boost::unique_lock<boost::mutex> jobLock = pJob->lock();

   json::Object jobStatus;
   getJobStatusJson(pJob, &jobStatus);

   jobLock.unlock();

   StreamSequence seq;
   if (getSequence(requestId, &seq))
      onData_({seq}, jobStatus);
}

bool JobStatusStream::getSubscribeAllUser(const boost::shared_lock<boost::shared_mutex>& lock,
                                          uint64_t requestId,
                                          std::string* pUser)
{
   // must have a shared lock before invoking this function
   BOOST_ASSERT(lock.owns_lock());

   SubscribeAllUsersMap::iterator iter = subscribeAllUsers_.find(requestId);
   if (iter == subscribeAllUsers_.end())
   {
      util::debugLog([requestId]{ return "Could not find subscribe all user for request id " +
                                  safe_convert::numberToString(requestId); });
      return false;
   }

   *pUser = iter->second;
   return true;
}

bool JobStatusStream::getSequence(uint64_t requestId, StreamSequence* pSequence)
{
   SequenceMap::iterator iter = sequences_.find(requestId);
   if (iter == sequences_.end())
      return false;

   // increment the sequence count for this request
   uint64_t seq = iter->second.fetch_add(1);

   pSequence->requestId = requestId;
   pSequence->seqId = seq;

   return true;
}

} // namespace impls
} // namespace job_launcher
} // namespace rstudio
