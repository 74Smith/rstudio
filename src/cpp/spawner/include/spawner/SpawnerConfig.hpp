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
}
}

namespace rstudio {
namespace spawner {

class Config : boost::noncopyable
{
private:
   class impl;

   // singleton
   friend Config& config();

public:
   Config();

   core::Error read();

   std::string address() const { return address_; }
   std::string adminUser() const { return adminUser_; }
   bool authEnabled() const { return authEnabled_; }

   std::vector<boost::shared_ptr<Cluster> > clusters() const { return clusters_; }

private:
   boost::scoped_ptr<impl> pImpl_;
   std::string address_;
   std::string adminUser_;
   bool authEnabled_;
   std::vector<boost::shared_ptr<Cluster> > clusters_;
};

Config& config();

} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_CONFIG_HPP

