/*
 * MultiVersion.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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

#include "MultiVersion.hpp"

#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/Exec.hpp>
#include <core/FilePath.hpp>

#include <core/r_util/RVersionsPosix.hpp>

#include <session/SessionOptions.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/RVersionSettings.hpp>

#include <session/projects/SessionProjects.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace multi_version {

namespace {

json::Value rVersionsAsJson()
{
   json::Array versionsJson;
   FilePath versionsPath = options().rVersionsPath();
   if (!versionsPath.empty())
   {
      // read the available versions from the versions file
      std::vector<r_util::RVersion> versions;
      Error error = r_util::validatedReadRVersionsFromFile(versionsPath,
                                                           &versions);
      if (!error)
      {
         BOOST_FOREACH(const r_util::RVersion& version, versions)
         {
            json::Object versionSpecJson;
            versionSpecJson["version"] = version.number();
            versionSpecJson["label"] = version.label();
            versionSpecJson["r_home"] = version.homeDir().absolutePath();
            versionsJson.push_back(versionSpecJson);
         }
      }
      else
      {
         LOG_ERROR(error);
      }

      return versionsJson;
   }
   else
   {
      return json::Value();
   }
}

json::Object rVersionsInfo()
{
   json::Object rVersionsInfoJson;

   // current R version
   rVersionsInfoJson["r_version"] = module_context::rVersion();
   rVersionsInfoJson["r_version_label"] = module_context::rVersionLabel();
   rVersionsInfoJson["r_home_dir"] = module_context::rHomeDir();

   // default R version
   session::Options& options = session::options();
   RVersionSettings versionSettings(module_context::userScratchPath(),
                                    FilePath(options.getOverlayOption(
                                                kSessionSharedStoragePath)));
   std::string defaultRVersion = options.defaultRVersion();
   if (!versionSettings.defaultRVersion().empty())
      defaultRVersion = versionSettings.defaultRVersion();
   rVersionsInfoJson["default_r_version"] = defaultRVersion;

   // default R version home
   std::string defaultRVersionHome = options.defaultRVersionHome();
   if (!versionSettings.defaultRVersionHome().empty())
      defaultRVersionHome = versionSettings.defaultRVersionHome();
   rVersionsInfoJson["default_r_version_home"] = defaultRVersionHome;

   // preserve R version of projects
   rVersionsInfoJson["restore_project_r_version"]
                           = versionSettings.restoreProjectRVersion();

   // available R versions
   rVersionsInfoJson["available_r_versions"] = rVersionsAsJson();

   return rVersionsInfoJson;
}

void onDeferredInit(bool newSession)
{
   // if this is a new session and we have a project then record the
   // project's R version
   using namespace module_context;
   if (newSession && projects::projectContext().hasProject())
   {
      std::string projectDir = createAliasedPath(
                                 projects::projectContext().directory());
      RVersionSettings verSettings(userScratchPath(),
                                   FilePath(session::options().getOverlayOption(
                                      kSessionSharedStoragePath)));
      verSettings.setProjectLastRVersion(projectDir, rVersion(), rHomeDir());
   }
}

void onSessionInfo(json::Object* pSessionInfo)
{
   (*pSessionInfo)["r_versions_info"] = rVersionsInfo();
}

void onSuspend(const r::session::RSuspendOptions&, Settings*)
{
}

void updateVersionsInfoOnClient()
{
   ClientEvent event(client_events::kRVersionsChanged, rVersionsInfo());
   module_context::enqueClientEvent(event);
}

void onResume(const core::Settings&)
{
   updateVersionsInfoOnClient();
}

Error getAvailableRVersions(const json::JsonRpcRequest& request,
                            json::JsonRpcResponse* pResponse)
{
   pResponse->setResult(rVersionsAsJson());
   return Success();
}

Error getProjectRVersion(const json::JsonRpcRequest& request,
                         json::JsonRpcResponse* pResponse)
{
   std::string projectDir;
   Error error = json::readParams(request.params, &projectDir);
   if (error)
      return error;

   std::string rVersion, rVersionHome;
   RVersionSettings versionSettings(module_context::userScratchPath(),
         core::FilePath(session::options().getOverlayOption(
                     kSessionSharedStoragePath)));
   versionSettings.readProjectLastRVersion(projectDir,
                                           &rVersion,
                                           &rVersionHome);

   json::Object versionJson;
   versionJson["version"] = rVersion;
   versionJson["r_home"] = rVersionHome;
   pResponse->setResult(versionJson);

   return Success();
}


} // anonymous namespace

Error initialize()
{
   using namespace module_context;
   events().onDeferredInit.connect(onDeferredInit);
   events().onSessionInfo.connect(onSessionInfo);
   events().onPreferencesSaved.connect(updateVersionsInfoOnClient);
   addSuspendHandler(SuspendHandler(onSuspend, onResume));

   using boost::bind;
   core::ExecBlock execBlock;
   execBlock.addFunctions()
      (bind(registerRpcMethod, "get_available_r_versions", getAvailableRVersions))
      (bind(registerRpcMethod, "get_project_r_version", getProjectRVersion))
   ;

   return execBlock.execute();
}


} // namespace multi_session
} // namespace modules
} // namespace session
} // namespace rstudio
