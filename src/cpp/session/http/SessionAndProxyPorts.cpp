/*
 * SessionAndProxyPorts.cpp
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

#include "session/http/SessionAndProxyPorts.hpp"

#include <shared_core/Error.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace proxy_ports {

namespace {

inline bool portInUse(unsigned short port)
{
   using namespace boost::asio::ip;

   boost::asio::io_service svc;
   tcp::acceptor a(svc);

   boost::system::error_code ec;
   a.open(tcp::v4(), ec) || a.bind({ tcp::v4(), port }, ec);

   return ec == boost::asio::error::address_in_use;
}

} // anonymous namespace

core::Error restrictedPort(const std::tuple<int, int>& portRange, std::string* pPort)
{
   int lower, upper;
   std::tie(lower, upper) = portRange;
   const int rangesize = upper - lower + 1;

   // Attempt to find a random open port in the range. Note that this is
   // inherently racy, because the port may no longer available by the time we
   // attempt to use it.
   srand(time(NULL));
   int port = lower + rand() % rangesize;

   // Attempt ~5 random ports. If we can't find an unused port in that time, just 
   // search linearly. 
   int retries = 0;
   bool portFound = false;
   while (!portFound && retries < 5)
   {
      ++retries;
      port = lower + rand() % rangesize;
      portFound = !portInUse(port);
   }

   if (!portFound)
   {
      for (port = lower; port <= upper; ++port)
      {
         if ((portFound = !portInUse(port)))
            break;
      }
   }

   if (portFound)
   {
      *pPort = std::to_string(port);
      return Success();
   }

   return systemError(boost::system::errc::no_such_device_or_address, "No ports available in the range " + std::to_string(lower) + "-" + std::to_string(upper), ERROR_LOCATION);
}

} // namespace proxy_ports
} // namespace session
} // namespace rstudio
