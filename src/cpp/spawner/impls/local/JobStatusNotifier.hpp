/*
 * JobStatusNotifier.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_IMPLS_LOCAL_JOB_STATUS_NOTIFIER_HPP
#define SPAWNER_IMPLS_LOCAL_JOB_STATUS_NOTIFIER_HPP

#include <map>

#include <boost/function.hpp>
#include <boost/thread/mutex.hpp>
#include <boost/signals2/signal.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

typedef boost::function<void(JobPtr)> JobStatusNotificationFunc;

class JobStatusNotifier
{
public:
   JobStatusNotifier() {}

   class SubscriptionHandle
   {
   public:
      virtual ~SubscriptionHandle();
   private:
      SubscriptionHandle(JobStatusNotifier& parent,
                         const std::string& jobId,
                         const boost::signals2::connection& con) :
         parent_(parent), jobId_(jobId), connection_(con) {}
      JobStatusNotifier& parent_;
      std::string jobId_;
      boost::signals2::connection connection_;

      friend class JobStatusNotifier;
   };

   boost::shared_ptr<SubscriptionHandle> subscribeToAll(const JobStatusNotificationFunc& func);
   boost::shared_ptr<SubscriptionHandle> subscribeToJob(const std::string& jobId,
                                                        const JobStatusNotificationFunc& func);

   // callers of this method must ensure the job lock is not owned before invocation
   // that could cause deadlock of any registerd subscribers if they need to acquire the lock
   void updateJobStatus(JobPtr job, const char* jobStatus);

private:
   JobStatusNotifier& me();

   // note: signals2 is thread-safe, so invocations on the signals do not need to be locked
   typedef boost::signals2::signal<void(JobPtr)> JobStatusSignal;
   typedef std::map<std::string, JobStatusSignal> JobSignalMap;

   JobStatusSignal subscribeAllSignal_;
   JobSignalMap jobSignalMap_;

   boost::mutex mutex_;

   friend class SubscriptionHandle;
};

} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_JOB_STATUS_NOTIFIER_HPP
