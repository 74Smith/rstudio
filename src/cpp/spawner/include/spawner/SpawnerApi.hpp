/*
 * SpawnerApi.hpp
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

#ifndef SPAWNER_API_HPP
#define SPAWNER_API_HPP

#include <boost/shared_ptr.hpp>

#include <core/http/AsyncConnection.hpp>
#include <spawner/Routing.hpp>

namespace rstudio {
namespace spawner {
namespace api {

// api endpoint impl definitions
// each api endpoint should be versioned to allow integration
// with the REST URL versioning scheme
//
// minor changes that do not break the interface do not require a new version to be written
// any interface changes necessitate creating an additional function with a higher version
// version identifiers should align with the version number of the Job Spawner when it is introduced
// (see SpawnerVersion.hpp)

// job endpoints
void createJob_v1(const std::string& user, boost::shared_ptr<core::http::AsyncConnection> pConnection);
void getJobs_v1(const std::string& user, boost::shared_ptr<core::http::AsyncConnection> pConnection);
void getJobStatuses_v1(const std::string& user, boost::shared_ptr<core::http::AsyncConnection> pConnection);
void getJob_v1(const std::string& user, boost::shared_ptr<core::http::AsyncConnection> pConnection,
               const PathParams& params);
void getJobStatus_v1(const std::string& user, boost::shared_ptr<core::http::AsyncConnection> pConnection,
                     const PathParams& params);
void controlJob_v1(const std::string& user, boost::shared_ptr<core::http::AsyncConnection> pConnection,
                   const PathParams& params);
void getJobOutput_v1(const std::string& user, boost::shared_ptr<core::http::AsyncConnection> pConnection,
                     const PathParams& params);
void getJobResourceUtilization_v1(const std::string& user,
      boost::shared_ptr<core::http::AsyncConnection> pConnection, const PathParams& params);

// cluster endpoints
void getClusters_v1(const std::string& user,
                    boost::shared_ptr<core::http::AsyncConnection> pConnection);

// misc endpoints
void getInfo_v1(const std::string& user,
                boost::shared_ptr<core::http::AsyncConnection> pConnection);

} // namespace api
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_CONFIG_HPP

