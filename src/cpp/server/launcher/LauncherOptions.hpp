/*
 * LauncherOptions.hpp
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

#ifndef LAUNCHER_OPTIONS_HPP
#define LAUNCHER_OPTIONS_HPP

#include <string>

#include <boost/utility.hpp>

namespace core {
   class ProgramStatus;
}

namespace launcher {

// singleton
class Options ;
Options& options();   
   
class Options : boost::noncopyable
{
private:
   Options() {}
   friend Options& options();
   // COPYING: boost::noncopyable
   
public:
   core::ProgramStatus read(int argc, char * const argv[]);

   std::string serverUser() const
   {
      return std::string(serverUser_.c_str());
   }

   std::string pamProfile() const
   {
      return std::string(pamProfile_.c_str());
   }

   std::string monitorSharedSecret() const
   {
      return std::string(monitorSharedSecret_.c_str());
   }
   
private:
   std::string serverUser_;
   std::string pamProfile_;
   std::string monitorSharedSecret_;
};

} // namespace launcher

#endif // LAUNCHER_OPTIONS_HPP

