/*
 * AdminOptions.cpp
 *
 * Copyright (C) 2009-16 by RStudio, PBC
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

#include <admin/AdminOptions.hpp>

#include <core/ProgramStatus.hpp>
#include <core/ProgramOptions.hpp>
#include <core/SocketRpc.hpp>
#include <core/system/Environment.hpp>

#include <server/ServerOptionsOverlay.hpp>

#include <admin/AdminConstants.hpp>

using namespace rstudio::core ;

namespace rstudio {
namespace admin {

Options& options()
{
   static Options instance ;
   return instance ;
}
   
ProgramStatus Options::read(int argc, char * const argv[])
{
   using namespace boost::program_options ;
   
   // get the shared secret
   monitorSharedSecret_ = core::system::getenv(kMonitorSharedSecretEnvVar);
   core::system::unsetenv(kMonitorSharedSecretEnvVar);

   // get rpc shared secret
   rpcSharedSecret_ = core::system::getenv(kServerRpcSecretEnvVar);
   core::system::unsetenv(kServerRpcSecretEnvVar);

   // admin options
   options_description admin("admin");
   admin.add_options()
      (kAdminMonitorDataPath,
       value<std::string>(&monitorDataPath_),
       "path for log and rrd database files")
      (kAdminMonitorMinuteArchiveDays,
       value<int>(&monitorMinuteArchiveDays_),
      "days of minute level rrd data maintained")
      (kAdminRrdRrdToolBinary,
       value<std::string>(&rrdRrdtoolBinary_),
       "path to rrdtool binary")
      (kAdminWwwPath,
       value<std::string>(&wwwPath_),
       "path for admin www files")
      (kAdminWwwFrameOrigin,
       value<std::string>(&wwwFrameOrigin_),
       "allowed origin for hosting frame") 
      (kAdminWwwIFrameEmbedding,
       value<bool>(&iFrameEmbedding_)->default_value(false),
       "whether to mark cookies as samesite=none for iframe embedding")
      (kAdminLegacyCookies,
       value<bool>(&legacyCookies_)->default_value(false),
       "whether to use legacy cookies without a samesite value or to emit a second legacy cookie for backwards compatibility when iframe embedding is in use")
      (kAdminUpstreamVersion,
       value<std::string>(&upstreamVersion_),
       "upstream version")
      (kAdminMonitorLogUseServerTimeZone,
       value<bool>(&monitorLogUseServerTimeZone_)->default_value(
                   false),
       "use server time zone when displaying monitor log")
      (kLauncherSessionsEnabled,
       value<bool>(&launcherSessions_),
       "whether launcher sessions are in use");
   
   // define program options
   program_options::OptionsDescription optionsDesc("rserver-admin");
   optionsDesc.commandLine.add(admin);

   // read options
   ProgramStatus status = core::program_options::read(optionsDesc, argc, argv);
   if (status.exit())
      return status;
   
   // return status
   return ProgramStatus::run();
}

} // namespace admin
} // namespace rstudio
