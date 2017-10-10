/*
 * PluginManagerSingleton.cpp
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

#include "PluginManagerSingleton.hpp"

namespace rstudio {
namespace spawner {
namespace plugins {

boost::shared_ptr<PluginManager> s_pluginManager;

boost::shared_ptr<PluginManager> pluginManager()
{
   return s_pluginManager;
}

} // namespace plugins
} // namespace spawner
} // namespace rstudio
