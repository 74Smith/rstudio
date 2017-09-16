/*
 * Cluster.hpp
 *
 * Copyright (C) 2017 by RStudio, Inc.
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

#ifndef SPAWNER_CLUSTER_HPP
#define SPAWNER_CLUSTER_HPP

#include <set>
#include <string>
#include <core/FilePath.hpp>

namespace rstudio {
namespace spawner {

class Cluster
{
public:
   std::string type() const { return type_; }
   void setType(const std::string& type) { type_ = type; }

   std::string pluginFile() const  { return pluginFile_; }
   void setPluginFile(const std::string& file) { pluginFile_ = file; }

   std::string name() const { return name_; }
   void setName(const std::string& name) { name_ = name; }

   std::string allowedGroups() { return allowedGroups_; }

private:
   std::string type_;
   std::string pluginFile_;
   std::string name_;
   std::string allowedGroups_;

   friend class Config;
};

} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_CONFIG_HPP

