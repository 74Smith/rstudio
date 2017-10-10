/*
 * PluginManagerSingleton.hpp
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

#ifndef SPAWNER_TESTS_PLUGIN_MANAGER_SINGLETON_HPP
#define SPAWNER_TESTS_PLUGIN_MANAGER_SINGLETON_HPP

#include <boost/shared_ptr.hpp>
#include <spawner/plugins/PluginManager.hpp>

namespace rstudio {
namespace spawner {
namespace plugins {

// define the PluginManager singleton (needed by the api layer)
extern boost::shared_ptr<PluginManager> s_pluginManager;

} // namespace plugins
} // namespace spawner
} // namespace rstudio

#endif // SPAWNER_TESTS_PLUGIN_MANAGER_SINGLETON_HPP
