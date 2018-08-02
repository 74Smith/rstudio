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

#include <server_core/http/ConnectionContext.hpp>

#include <spawner/Routing.hpp>

namespace rstudio {
namespace spawner {
namespace api {

// ApiError
// these are serialized and returned to the client when an error occurs
struct ApiError
{
   ApiError(int httpStatus, int extendedErrorCode, const std::string& message) :
      httpStatus(httpStatus), errorCode(extendedErrorCode), message(message) {}

   int httpStatus;
   int errorCode;
   std::string message;
};


// api endpoint impl definitions
// each api endpoint should be versioned to allow integration
// with the REST URL versioning scheme
//
// minor changes that do not break the interface do not require a new version to be written
// any interface changes necessitate creating an additional function with a higher version
// version identifiers should align with the version number of the Job Spawner when it is introduced
// (see SpawnerVersion.hpp)

namespace v1 {

// job endpoints
void createJob(boost::shared_ptr<server_core::http::ConnectionContext> pContext);
void getJobs(boost::shared_ptr<server_core::http::ConnectionContext> pContext);
void getJobStatuses(boost::shared_ptr<server_core::http::ConnectionContext> pContext);
void getJob(boost::shared_ptr<server_core::http::ConnectionContext> pContext, const PathParams& params);
void getJobStatus(boost::shared_ptr<server_core::http::ConnectionContext> pContext, const PathParams& params);
void controlJob(boost::shared_ptr<server_core::http::ConnectionContext> pContext, const PathParams& params);
void getJobOutput(boost::shared_ptr<server_core::http::ConnectionContext> pContext, const PathParams& params);
void getJobResourceUtilization(boost::shared_ptr<server_core::http::ConnectionContext> pContext, const PathParams& params);
void getJobNetwork(boost::shared_ptr<server_core::http::ConnectionContext> pContext, const PathParams& params);

// cluster endpoints
void getClusters(boost::shared_ptr<server_core::http::ConnectionContext> pContext);

// misc endpoints
void getInfo(boost::shared_ptr<server_core::http::ConnectionContext> pContext);

// used to encode/decode our base-64 encoded job ID into the cluster it belongs to and the
// actual ID used by the cluster
// job IDs used are in the form [Cluster name]:[Cluster-assigned job id]
bool encodeJobId(const std::string& cluster, const std::string& jobId, std::string* pEncoded);
bool decodeJobId(const std::string& jobId, std::string* pCluster, std::string* pRealId);

} // namespace v1
} // namespace api
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_CONFIG_HPP

