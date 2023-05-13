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

inline bool portInUse(unsigned short port)
{
   using namespace boost::asio::ip;

   boost::asio::io_service svc;
   tcp::acceptor a(svc);

   boost::system::error_code ec;
   a.open(tcp::v4(), ec) || a.bind({ tcp::v4(), port }, ec);

   return ec == boost::asio::error::address_in_use;
}

inline std::string restrictedPort(const std::tuple<int, int>& portRange)
{
   int lower, upper;
   std::tie(lower, upper) = portRange;
   const int rangesize = upper - lower + 1;

   // Attempt to find a random open port in the range. Note that this is
   // inherently racy, because the port may no longer available by the time we
   // attempt to use it.
   srand(time(NULL));
   int port = lower + rand() % rangesize;
   while (portInUse(port))
   {
      port = lower + rand() % rangesize;
   }

   return std::to_string(port);
}

#endif // SESSION_AND_PROXY_PORTS_HPP
