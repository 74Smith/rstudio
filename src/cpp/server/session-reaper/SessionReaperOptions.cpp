/*
 * SessionReaperOptions.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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


#include "SessionReaperOptions.hpp"

#include <core/ProgramOptions.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session_reaper {

Options& options()
{
   static Options instance;
   return instance;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options;

   // reaper options
   options_description sessionReaper("session-reaper");
   sessionReaper.add_options()
      ("global-sessions-dir",
       value<std::string>(&globalSessionsDir_),
       "root directory where global sessions are stored")
      ("shared-storage-path",
       value<std::string>(&sharedStoragePath_),
       "shared storage path")
      ("server-multiple-sessions",
       value<bool>(&multiSession_),
       "multi session mode")
      ("launcher-sessions-enabled",
       value<bool>(&launcherSessions_),
       "launcher sessions mode")
      ("session-use-file-storage",
       value<bool>(&sessionUseFileStorage_),
       "Whether to use the file system to store metadata about the session storage or the internal database. Setting this to false may require special network configuration. See [Session Storage](../server_management/session_storage.html) for more information.");
   
   // define program options (allow positional specification)
   program_options::OptionsDescription optionsDesc("rserver-session-reaper");
   optionsDesc.commandLine.add(sessionReaper);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;

   // return status
   return ProgramStatus::run();
}

} // namespace launcher
} // namespace rstudio
