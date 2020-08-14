/*
* SlurmResourceUtilizationStream.hpp
*
* Copyright (C) 2020 by RStudio, PBC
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

#ifndef LAUNCHER_IMPLS_SLURM_RESOURCE_UTILIZATION_STREAM_HPP
#define LAUNCHER_IMPLS_SLURM_RESOURCE_UTILIZATION_STREAM_HPP

#include <shared_core/Error.hpp>

#include <boost/asio/deadline_timer.hpp>
#include <boost/enable_shared_from_this.hpp>

#include <impls/ResourceUtilizationStream.hpp>

#include "SlurmApi.hpp"

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

class SlurmResourceUtilizationStream :
   public ResourceUtilizationStream,
   public boost::enable_shared_from_this<SlurmResourceUtilizationStream>
{
public:
   SlurmResourceUtilizationStream(std::string jobId,
                                  uint64_t requestId,
                                  std::string username,
                                  SlurmApiPtr& api,
                                  OnResourceStreamDataFunc onData);

   virtual ~SlurmResourceUtilizationStream() {};

   core::Error init() override;

protected:
   void cleanup() override;

private:
   typedef boost::shared_ptr<SlurmResourceUtilizationStream> SharedThis;

   std::string jobId_;
   SlurmApiPtr api_;
   boost::asio::deadline_timer timer_;
   std::string user_;

   void startTimer(const boost::posix_time::seconds& seconds);
   static void onTimerCallback(const boost::weak_ptr<SlurmResourceUtilizationStream>& instance,
                               const boost::system::error_code& ec);
   void onError(const core::Error& error);

   void getMetrics();
   void emitResourceUtilization(const std::string& cpuTime,
                                const std::string& virtualMemory,
                                const std::string& residentMemory);


};

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
