/*
 * KubernetesObjectHelpers.hpp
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

#ifndef RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_OBJECT_HELPERS_HPP
#define RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_OBJECT_HELPERS_HPP

#include <shared_core/Error.hpp>
#include <shared_core/json/Json.hpp>

#include <impls/Job.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

core::Error kubernetesTimeToPTime(const std::string& kubernetesTimeStr,
                                  boost::posix_time::ptime* pOutTime);

const char* kubernetesPhaseToJobStatus(const std::string phase);

void jobToKubernetesServiceObject(JobPtr pJob,
                                  core::json::Object* pKubernetesServiceObj);

core::Error jobToKubernetesJobObject(JobPtr pJob,
                                     double cpuRequestRatio,
                                     double memoryRequestRatio,
                                     core::json::Object* pKubernetesJobObj);

core::Error infoFromKubernetesJobResponse(const core::json::Object& kubernetesResponse,
                                          std::string* pJobName,
                                          std::string* pUid,
                                          boost::posix_time::ptime* pCreationTime);

core::Error kubernetesJobObjectToJob(const core::json::Object& kubernetesJob,
                                     JobPtr* ppOutJob);

core::Error fillJobWithKubernetesServiceData(JobPtr pJob,
                                             const core::json::Object& kubernetesService);

core::Error getNameFromKubernetesObject(const core::json::Object& pod,
                                    std::string* pOut);

core::Error getJobNameFromKubernetesObject(const core::json::Object& object,
                                           std::string* pOut);

double getKubernetesMultiplier(const std::string& multiplierStr);

int getKubernetesWindow(const std::string& windowStr);

std::vector<std::string> getIpAddressesForNode(const core::json::Array& nodes,
                                               const std::string& nodeAddress);

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // RSTUDIO_LAUNCHER_IMPLS_KUBERNETES_OBJECT_HELPERS_HPP
