/*
 * PluginRequestTests.cpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#include <boost/function.hpp>
#include <boost/shared_ptr.hpp>

#include <launcher/plugins/PluginRequest.hpp>

#include <tests/TestThat.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

using namespace rstudio::core;
namespace json = rapid_json;

context("PluginRequestTests")
{
   test_that("ClusterInfoRequest deserializes correctly")
   {
      // create expectation
      json::Object clusterInfoObj;
      clusterInfoObj["requestId"] = 1;
      clusterInfoObj["username"] = "bdole";
      clusterInfoObj["messageType"] = RequestType::ClusterInfoRequest;

      boost::shared_ptr<PluginRequest> request = PluginRequest::fromJson(clusterInfoObj);
      boost::shared_ptr<ClusterInfoRequest> clusterInfoRequest = boost::static_pointer_cast<ClusterInfoRequest>(request);

      CHECK(clusterInfoRequest);
      CHECK(clusterInfoRequest->isValid());

      CHECK(clusterInfoRequest->requestId == 1);
      CHECK(clusterInfoRequest->username == "bdole");
      CHECK(clusterInfoRequest->messageType() == RequestType::ClusterInfoRequest);
   }

} // context

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio

