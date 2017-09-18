/*
 * SpawnerMain.cpp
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

#include <sstream>

#include <core/system/PosixSystem.hpp>
#include <spawner/SpawnerConfig.hpp>
#include <spawner/SpawnerMain.hpp>

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace spawner {

} // namespace spawner
} // namespace rstudio

int main (int argc, char * const argv[])
{
   // initialize system log so we capture all errors including ones which occur reading the config file
   core::system::initializeSystemLog("rstudio-spawner", core::system::kLogLevelWarning);

   // read program options
   spawner::Config& config = spawner::config();
   Error error = config.read();
   if (error)
   {
      LOG_ERROR(error);
      return EXIT_FAILURE;
   }

   return EXIT_SUCCESS;
}
