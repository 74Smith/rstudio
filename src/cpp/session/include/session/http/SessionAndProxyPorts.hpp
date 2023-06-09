/*
 * SessionAndProxyPorts.hpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#ifndef SESSION_AND_PROXY_PORTS_HPP
#define SESSION_AND_PROXY_PORTS_HPP

#include <boost/asio.hpp>

namespace rstudio {
namespace core {
   class Error;
} // namespace core
} // namespace rstudio

namespace rstudio {
namespace session {
namespace proxy_ports {

core::Error restrictedPort(const std::tuple<int, int>& portRange, std::string* pPort);

} // namespace proxy_ports
} // namespace session
} // namespace rstudio

#endif // SESSION_AND_PROXY_PORTS_HPP
