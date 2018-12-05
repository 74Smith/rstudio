/*
 * KubernetesOutputStream.cpp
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

#include "KubernetesOutputStream.hpp"

#include <boost/asio.hpp>
#include <boost/bind.hpp>

#include <core/SafeConvert.hpp>

#include "KubernetesObjectHelpers.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

using namespace core;
using namespace core::system;
namespace json = rapid_json;

KubernetesOutputStream::KubernetesOutputStream(const std::string& jobName,
                                               const KubernetesApiPtr& api,
                                               OnOutputStreamDataFunc onData,
                                               OnOutputStreamErrorFunc onError) :
   OutputStream(onData, onError),
   jobName_(jobName),
   api_(api),
   outputWritten_(false)
{
}

Error KubernetesOutputStream::init()
{
   boost::shared_ptr<KubernetesOutputStream> instance = shared_from_this();

   api_->getJobPods(jobName_,
    [=](const json::Array& pods)
    {
       if (pods.size() == 0)
       {
          LOG_ERROR_MESSAGE("Cannot get job output for job " + jobName_ + ": job has no pods");
          instance->onError_();
          return;
       }

       // simply read logs from first pod (each job should only have one pod)
       const json::Object& pod = pods.front().get_obj();

       std::string podName;
       Error error = getPodNameFromPodObject(pod, &podName);
       if (error)
       {
          LOG_ERROR(error);
          instance->onError_();
          return;
       }

       instance->streamHandle_ = instance->api_->watchPodLogs(podName,
        [=](const std::string& output)
        {
           if (output.empty())
           {
              // output stream is complete, end the stream
              completeStream();
              return;
           }

           outputWritten_ = true;
           reportOutput(ProcessOutputType::Mixed, output);
        },
        [=](const Error& error)
        {
           LOG_ERROR(error);

           if (!outputWritten_)
              instance->onError_();
           else
              completeStream();
        });
    },
    [=](const Error& error)
    {
       LOG_ERROR(error);

       // stop the stream - something is wrong and job output cannot be found
       if (!outputWritten_)
          instance->onError_();
       else
          completeStream();
    });
   return Success();
}

void KubernetesOutputStream::cleanup()
{
   streamHandle_.reset();
}

void KubernetesOutputStream::endStream()
{
   // impls told to end the stream when job has transitioned to terminal state
   // however, kubernetes will tell us when the job is done streaming
   // do nothing
}

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio
