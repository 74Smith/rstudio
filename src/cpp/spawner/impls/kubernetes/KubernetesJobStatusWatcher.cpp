/*
 * KubernetesJobStatusWatcher.cpp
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

#include "KubernetesJobStatusWatcher.hpp"

namespace rstudio {
namespace spawner {
namespace impls {
namespace kubernetes {

using namespace rstudio::core;

KubernetesJobStatusWatcher::KubernetesJobStatusWatcher(const KubernetesApiPtr& api,
                                                       const JobStatusNotifierPtr& notifier) :
   api_(api), notifier_(notifier)
{
}

Error KubernetesJobStatusWatcher::initialize()
{

}

} // namespace kubernetes
} // namespace impls
} // namespace spawner
} // namespace rstudio
