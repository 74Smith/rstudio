/*
 * ServerWorkbenchesOptions.hpp
 *
 * Copyright (C) 2020 by RStudio, Inc.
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

#ifndef SERVER_WORKBENCHES_OPTIONS_HPP
#define SERVER_WORKBENCHES_OPTIONS_HPP

#include <boost/utility.hpp>

#include <core/ProgramOptions.hpp>

namespace rstudio {
namespace server {
namespace workbenches {

// singleton
class Options;
Options& options();

class Options : boost::noncopyable
{
private:
   Options()
   {
   }
   friend Options& options() ;

   // COPYING: boost::noncopyable

public:
   // read options
   core::ProgramStatus read();
   virtual ~Options() {}

   bool enabled() const { return enabled_; }

   const std::string& exe() const { return exe_; }
   const std::string& args() const { return args_; }

   const std::string& defaultSessionCluster() const { return defaultSessionCluster_; }
   const std::string& sessionClusters() const { return sessionClusters_; }
   const std::string& defaultSessionContainerImage() const { return defaultSessionContainerImage_; }
   const std::string& sessionContainerImages() const { return sessionContainerImages_; }

private:
   bool enabled_;

   std::string exe_;
   std::string args_;

   std::string defaultSessionCluster_;
   std::string sessionClusters_;
   std::string defaultSessionContainerImage_;
   std::string sessionContainerImages_;
};

} // namespace workbenches
} // namespace server
} // namespace rstudio

#endif // SERVER_WORKBENCHES_OPTIONS_HPP

