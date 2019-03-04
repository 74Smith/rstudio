/*
* SlurmTimezone.hpp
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

#ifndef LAUNCHER_IMPLS_SLURM_SLURM_TIME_ZONE_HPP
#define LAUNCHER_IMPLS_SLURM_SLURM_TIME_ZONE_HPP

#include <boost/enable_shared_from_this.hpp>

#include <boost/asio/deadline_timer.hpp>
#include <boost/asio/io_service.hpp>
#include <boost/date_time/local_time/local_time_types.hpp>
#include <boost/function.hpp>
#include <boost/thread/mutex.hpp>

#include <core/Error.hpp>

namespace rstudio {
namespace core {
namespace system {
   class AsioProcessSupervisor;
}
}
}

namespace rstudio {
namespace job_launcher {
namespace impls {
namespace slurm {

class SlurmTimeZone : public boost::enable_shared_from_this<SlurmTimeZone>
{
public:
   explicit SlurmTimeZone(boost::asio::io_service& ioService);

   core::Error initialize();
   core::Error parseTime(const std::string& timeStr, boost::posix_time::ptime* pPTime);

private:
   boost::posix_time::time_duration tzDiff_;
   const std::string& slurmServiceUser_;
   boost::function<void(boost::system::error_code)> refreshHandler_;
   boost::asio::deadline_timer refreshTimer_;
   boost::mutex mutex_;

   core::Error setTz();
   core::Error getTzFromDate(boost::local_time::time_zone_ptr* pTz);
   core::Error getTzFromDiff(boost::posix_time::time_duration* pTdiff);
};

typedef boost::shared_ptr<SlurmTimeZone> SlurmTimeZonePtr;

} // namespace slurm
} // namespace impls
} // namespace job_launcher
} // namespace rstudio

#endif
