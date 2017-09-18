/*
 * SpawnerConfig.hpp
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

#ifndef SPAWNER_CONFIG_HPP
#define SPAWNER_CONFIG_HPP

#include <boost/shared_ptr.hpp>
#include <string>

#include <spawner/Cluster.hpp>

#define kSpawnerConfig "/etc/rstudio/spawner.conf"

namespace rstudio {
namespace core {
   class Error;
   class FilePath;
}
}

namespace rstudio {
namespace spawner {

class Config : boost::noncopyable
{
private:
   // impl
   class impl;
   boost::shared_ptr<impl> pImpl_;

   // singleton
   friend Config& config();
   Config();

public:
   core::Error read();

   std::string address() const;
   std::string adminUser() const;
   bool authEnabled() const;
   int wwwThreadPoolSize() const;
   bool enableDebugLogging() const;
   core::FilePath scratchPath() const;
   std::vector<boost::shared_ptr<Cluster> > clusters() const;
};

Config& config();

} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_CONFIG_HPP

