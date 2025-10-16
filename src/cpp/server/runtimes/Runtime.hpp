/*
 * Runtime.hpp
 *
 * Copyright (C) 2025 by Posit, PBC
 *
 * Unless you have received this program directly from Posit pursuant
 * to the terms of a commercial license agreement with Posit, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */
#include <core/Result.hpp>
#include <shared_core/Error.hpp>

#include <string>
#include <boost/date_time/posix_time/posix_time.hpp>

#ifndef RUNTIME_HPP
#define RUNTIME_HPP
   
using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace runtimes {

enum RuntimeLanguage
{
   R,
   Python
};

inline core::Result<std::string> statusToString(RuntimeLanguage status)
{
   switch (status)
   {
      case RuntimeLanguage::R:
         return "r";
      case RuntimeLanguage::Python:
         return "python";
   }
   return Unexpected(systemError(boost::system::errc::invalid_argument, "Invalid RuntimeLanguage enum value", ERROR_LOCATION));
}

inline core::Result<RuntimeLanguage> stringToStatus(const std::string& statusStr)
{
   if (statusStr == "r")
      return RuntimeLanguage::R;
   else if (statusStr == "python")
      return RuntimeLanguage::Python;

   return Unexpected(systemError(boost::system::errc::invalid_argument, "Invalid RuntimeLanguage string: " + statusStr, ERROR_LOCATION));
}


// Runtime represents a computational runtime environment.
struct Runtime {
   std::string runtimeId;
   std::string clusterName;
   boost::optional<std::string> resourceId;
   RuntimeLanguage language;
   std::string displayName;
   std::string source;
   std::string path;
   std::string executable;
   boost::posix_time::ptime createdTime;
   boost::posix_time::ptime updatedTime;
};

// RuntimeCreate is used to define the parameters for creating a new runtime.
struct RuntimeCreate {
   std::string clusterName;
   boost::optional<std::string> resourceId;
   RuntimeLanguage language;
   std::string displayName;
   std::string source;
   std::string path;
   std::string executable;
};

}
}
}

#endif // RUNTIME_HPP
