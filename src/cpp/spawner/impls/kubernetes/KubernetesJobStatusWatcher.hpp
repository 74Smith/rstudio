/*
 * KubernetesJobStatusWatcher.hpp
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

#ifndef RSTUDIO_SPAWNER_IMPLS_KUBERNETES_JOB_STATUS_WATCHER_HPP
#define RSTUDIO_SPAWNER_IMPLS_KUBERNETES_JOB_STATUS_WATCHER_HPP

#include <impls/JobStatusNotifier.hpp>

#include "KubernetesApi.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

class KubernetesJobStatusWatcher
{
public:
   KubernetesJobStatusWatcher(const KubernetesApiPtr& api,
                              const JobStatusNotifierPtr& notifier);

   core::Error initialize();


private:
   typedef boost::shared_ptr<KubernetesJobStatusWatcher> SharedThis;

   KubernetesApiPtr api_;
   JobStatusNotifierPtr notifier_;
};

typedef boost::shared_ptr<KubernetesJobStatusWatcher> KubernetesJobStatusWatcherPtr;

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // RSTUDIO_SPAWNER_IMPLS_KUBERNETES_JOB_STATUS_WATCHER_HPP
