/*
 * AdminUtils.hpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#ifndef SERVER_ADMIN_UTILS_HPP
#define SERVER_ADMIN_UTILS_HPP

#include <iosfwd>
#include <string>
#include <map>

#include <core/system/Process.hpp>

namespace core {
   class Error;
   namespace http {
      class Request;
   }
}

namespace monitor {
namespace rrd {
   class RRDGraph;
}
}

namespace admin {
namespace utils {

core::system::ProcessSupervisor& processSupervisor();

monitor::rrd::RRDGraph& rrdGraph();

core::Error renderTemplate(const std::string& name,
                           const std::map<std::string,std::string>& vars,
                           std::ostream& ostr);

bool isRequestFromSuperuser(const core::http::Request& request);

bool canLoginAsUser(const core::http::Request& request);

} // namesapce utils
} // namespace admin

#endif // SERVER_ADMIN_UTILS_HPP

