/*
 * UrlPorts.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include <server_core/UrlPorts.hpp>
#include <core/SafeConvert.hpp>
#include <core/RegexUtils.hpp>
#include <iomanip>

#define TRANSFORM_PORT(x)   ((x * 8854)  % 65535)
#define DETRANSFORM_PORT(x) ((x * 61279) % 65535)

namespace rstudio {
namespace server_core {

std::string transformPort(const std::string& token, int port)
{
   try
   {
      // split the token into the multiplier and the key
      int multiplier = std::stoi(token.substr(0, 4), nullptr, 16);
      unsigned long key = std::stoul(token.substr(5), nullptr, 16);

      // xor with the key and return
      std::ostringstream oss;
      oss << std::setw(8) << std::setfill('0') << std::hex << 
             ((TRANSFORM_PORT(port) * multiplier) ^ key);
      std::cerr << "port transformed " << token << " - " << port << " => " << oss.str() <<
         std::endl;
      return oss.str();
   }
   CATCH_UNEXPECTED_EXCEPTION

   // return empty string for unexpected port
   return std::string();
}

int detransformPort(const std::string& token, const std::string& port)
{
   try
   {
      // split the token into the multiplier and the key
      int multiplier = std::stoi(token.substr(0, 4), nullptr, 16);
      unsigned long key = std::stoul(token.substr(5), nullptr, 16);

      std::cerr << "port detransformed " << token << " - " << port << " => " << DETRANSFORM_PORT((std::stoul(port) ^ key) / multiplier) <<
         std::endl;
      return DETRANSFORM_PORT((std::stoul(port) ^ key) / multiplier);
   }
   CATCH_UNEXPECTED_EXCEPTION

   // return invalid port on failure
   return -1;
}

bool portmapPathForLocalhostUrl(const std::string& url, const std::string& token, 
      std::string* pPath)
{
   // match an http URL (ipv4 localhost or ipv6 localhst) and extract the port
   boost::regex re("http[s]?://(?:localhost|127\\.0\\.0\\.1|::1|\\[::1\\]):([0-9]+)(/.*)?");
   boost::smatch match;
   if (core::regex_utils::search(url, match, re))
   {
      bool ipv6 = (url.find("::1") != std::string::npos);

      // calculate the path
      std::string path = match[2];
      if (path.empty())
         path = "/";
      std::string portPath = ipv6 ? "p6/" : "p/";
      std::cerr << "portmap " << url << std::endl;

      // convert port
      auto port = core::safe_convert::stringTo<int>(match[1]);
      if (!port)
         return false;

      // create and return computed path
      path = portPath + 
             transformPort(token, *port) + 
             path;
      *pPath = path;
      return true;
   }
   else
   {
      return false;
   }
}

}  // namespace server_core
}  // namespace rstudio
