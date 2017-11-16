/*
 * ResourceUtilization.hpp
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

#ifndef SPAWNER_IMPLS_LOCAL_RESOURCE_UTILIZATION_HPP
#define SPAWNER_IMPLS_LOCAL_RESOURCE_UTILIZATION_HPP

#include <sys/times.h>

#include <core/Error.hpp>

namespace rstudio {
namespace spawner {
namespace impls {
namespace local {

class ResourceUtilization
{
public:
   explicit ResourceUtilization(pid_t pid);

   // initialize collection of utilization metrics - must be called once after construction
   // and before any other methods are invoked
   core::Error init();

   // gets the average cpu percent since init or the last time the method was invoked
   core::Error getCpuPercent(double* pPercent);

   // gets the total elapsed cpu time of the process in seconds
   core::Error getCpuElapsedTimeSeconds(double* pElapsed);

   // gets the total amount of memory physically used by the process in MB
   core::Error getPhysicalMemoryUsageMB(double* pPhysicalMemMb);

   // gets the total amount of virtual memory used by the process in MB
   core::Error getVirtualMemoryUsageMB(double* pVirtualMemMb);

private:
   pid_t pid_;
   clock_t lastSystemTicks_;
   clock_t lastProcTicks_;
   long clockTicksPerSecond_;
   long bytesPerPage_;

   template<typename IndexType, typename StorageType, typename... Args>
   core::Error readStatFields(const core::FilePath& statFile, IndexType index,
                              StorageType store, Args... args);

   template<typename IndexType, typename StorageType>
   core::Error readStatFields(const core::FilePath& statFile, IndexType index, StorageType store);

   core::Error getSystemTicks(clock_t* pTicks);
   core::Error getProcessTicks(clock_t *pTicks);
   core::Error getChildPids(std::vector<pid_t>* pPids);
   core::Error getMemoryUsageMB(int type, double* pMemMb);
   double convertNumPagesToSizeMB(uint64_t numPages);
};




} // namespace local
} // namespace impls
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_IMPLS_LOCAL_RESOURCE_UTILIZATION_HPP
