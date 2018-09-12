/*
 * KubernetesOutputStream.hpp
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

#ifndef LAUNCHER_IMPLS_KUBERNETES_OUTPUT_STREAM_HPP
#define LAUNCHER_IMPLS_KUBERNETES_OUTPUT_STREAM_HPP

#include <impls/OutputStream.hpp>

#include "KubernetesApi.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace kubernetes {

class KubernetesOutputStream : public OutputStream,
                               public boost::enable_shared_from_this<KubernetesOutputStream>
{
public:
   KubernetesOutputStream(const std::string& jobName,
                          const KubernetesApiPtr& api,
                          OnOutputStreamDataFunc onData,
                          OnOutputStreamErrorFunc onError);
   virtual ~KubernetesOutputStream() {}

   virtual core::Error init();
   virtual void endStream();

protected:
   virtual void cleanup();

private:
   std::string jobName_;
   KubernetesApiPtr api_;
   KubernetesApi::StreamHandle streamHandle_;

   std::atomic<bool> outputWritten_;
};

} // namespace kubernetes
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_KUBERNETES_OUTPUT_STREAM_HPP
