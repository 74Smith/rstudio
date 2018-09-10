/*
 * PluginResponseTests.cpp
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

#include <launcher/plugins/PluginResponse.hpp>

#include <tests/TestThat.hpp>

namespace rstudio {
namespace job_launcher {
namespace plugins {

using namespace rstudio::core;
namespace json = rapid_json;

context("PluginResponseTests")
{
   test_that("JobStateResponse deserializes correctly")
   {
      // create job state response expectation
      json::Object responseJson;
      json::Array jobsArray;
      json::Object jobObj;
      jobObj["id"] = "MyJobId";
      jobObj["name"] = "A happy little job";
      jobObj["status"] = "Running";
      jobObj["exitCode"] = -1;
      jobsArray.push_back(jobObj);
      responseJson["requestId"] = 1;
      responseJson["responseId"] = 1;
      responseJson["messageType"] = ResponseType::JobStateResponse;
      responseJson["jobs"] = jobsArray;

      boost::shared_ptr<PluginResponse> response = PluginResponse::fromJson(responseJson);
      boost::shared_ptr<JobStateResponse> jsResp = boost::static_pointer_cast<JobStateResponse>(response);

      CHECK(jsResp);
      CHECK(jsResp->isValid());

      REQUIRE(jsResp->jobs.size() == 1);
      CHECK(jsResp->jobs.at(0).jobId == "MyJobId");
   }

   test_that("JobStatusResponse deserializes correctly")
   {
      // create job status response expectation
      json::Object responseJson;
      json::Array sequencesArray;
      json::Object sequence;
      sequence["requestId"] = 1;
      sequence["seqId"] = 2;
      sequencesArray.push_back(sequence);
      responseJson["responseId"] = 2;
      responseJson["messageType"] = ResponseType::JobStatusResponse;
      responseJson["sequences"] = sequencesArray;
      responseJson["id"] = "MyJobId";
      responseJson["name"] = "Happy little job";
      responseJson["status"] = "Running";

      boost::shared_ptr<PluginResponse> response = PluginResponse::fromJson(responseJson);
      boost::shared_ptr<JobStatusResponse> jsResp = boost::static_pointer_cast<JobStatusResponse>(response);

      CHECK(jsResp);
      CHECK(jsResp->isValid());

      REQUIRE(jsResp->sequences.size() == 1);
      CHECK(jsResp->sequences.at(0).requestId == 1);
      CHECK(jsResp->sequences.at(0).seqId == 2);
      CHECK(jsResp->jobId == "MyJobId");
      CHECK(jsResp->jobName == "Happy little job");
      CHECK(jsResp->status == "Running");
   }

} // context

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio
