/*
 * PluginManagerSingleton.cpp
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

#include "PluginManagerSingleton.hpp"

namespace rstudio {
namespace job_launcher {
namespace plugins {

boost::shared_ptr<PluginManager> s_pluginManager;

// defines the singleton for plugin manager
boost::shared_ptr<PluginManager> pluginManager()
{
   return s_pluginManager;
}

// accessor for grabbing our static variable
// this allows the caller to modify/prepare a PluginManager object
// in tests before it is used by the code-under-test when accessing the singleton
boost::shared_ptr<PluginManager>& pluginManagerRef()
{
   return s_pluginManager;
}

} // namespace plugins
} // namespace job_launcher
} // namespace rstudio
