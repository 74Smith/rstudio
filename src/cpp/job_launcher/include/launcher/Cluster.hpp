/*
 * Cluster.hpp
 *
 * Copyright (C) 2017-18 by RStudio, Inc.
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

#ifndef LAUNCHER_CLUSTER_HPP
#define LAUNCHER_CLUSTER_HPP

#include <set>
#include <string>
#include <shared_core/FilePath.hpp>

namespace rstudio {
namespace job_launcher {

class Cluster
{
public:
   Cluster() {}
   Cluster(const std::string& type, const std::string& name, const std::string& exePath,
           const std::set<std::string>& allowedGroups = std::set<std::string>()) :
      type_(type), name_(name), pluginFile_(exePath), allowedGroups_(allowedGroups) {}

   std::string type() const { return type_; }
   std::string name() const { return name_; }
   core::FilePath pluginFile() const  { return core::FilePath(pluginFile_); }
   std::string configFile() const { return configFile_; }
   std::set<std::string> allowedGroups() { return allowedGroups_; }

private:
   std::string type_;
   std::string name_;
   std::string pluginFile_;
   std::string configFile_;
   std::set<std::string> allowedGroups_;

   friend class Config;
};

} // namespace job_launcher
} // namespace rstudio

#endif // LAUNCHER_CONFIG_HPP

