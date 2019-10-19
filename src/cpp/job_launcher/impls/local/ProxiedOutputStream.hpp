/*
 * ProxiedOutputStream.hpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#ifndef LAUNCHER_IMPLS_PROXIED_OUTPUT_STREAM_HPP
#define LAUNCHER_IMPLS_PROXIED_OUTPUT_STREAM_HPP

#include <boost/enable_shared_from_this.hpp>

#include <shared_core/Error.hpp>

#include <impls/OutputStream.hpp>

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace local {

class NodeManager;

class ProxiedOutputStream : public OutputStream,
                            public boost::enable_shared_from_this<ProxiedOutputStream>
{
public:
   ProxiedOutputStream(const boost::shared_ptr<NodeManager>& nodeManager,
                       const std::string& node,
                       int outputType,
                       const std::string& encodedJobId,
                       const std::string& username,
                       OnOutputStreamDataFunc onData,
                       OnOutputStreamErrorFunc onError);

   virtual ~ProxiedOutputStream() {}

   core::Error init() override;

protected:
   virtual void endStream() override;
   virtual void cleanup() override;

private:
   boost::shared_ptr<NodeManager> nodeManager_;
   std::string node_;
   int outputType_;
   std::string encodedJobId_;
   std::string username_;

   void connectToStream();

   static void onErrorCallback(const boost::weak_ptr<ProxiedOutputStream>& weak,
                               const core::Error& error);
   void onError(const core::Error& error);

   static bool onChunkCallback(const boost::weak_ptr<ProxiedOutputStream>& weak,
                               const core::http::Response& response,
                               const std::string& chunk);
   bool onChunk(const core::http::Response& response,
                const std::string& chunk);
};

} // namespace local
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_IMPLS_PROXIED_OUTPUT_STREAM_HPP
