/*
 * AdminUtils.hpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#ifndef SERVER_ADMIN_UTILS_HPP
#define SERVER_ADMIN_UTILS_HPP

#include <iosfwd>
#include <string>
#include <map>

#include <shared_core/SafeConvert.hpp>
#include <core/system/Process.hpp>

namespace rstudio {
namespace core {
   class Error;
   namespace http {
      class Request;
      class AsyncConnection;
   }
}
}

namespace rstudio {
namespace monitor {
namespace rrd {
   class RRDGraph;
}
}
}

namespace rstudio {
namespace admin {
namespace utils {

core::system::ProcessSupervisor& processSupervisor();

monitor::rrd::RRDGraph& rrdGraph();

bool isRequestFromSuperuser(const core::http::Request& request);

bool canLoginAsUser(const core::http::Request& request);

std::string importChartsHTML();

void licenseUsageHandler(boost::shared_ptr<core::http::AsyncConnection> pConnection);

} // namesapce utils
} // namespace admin
} // namespace rstudio

#endif // SERVER_ADMIN_UTILS_HPP

