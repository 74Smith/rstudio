/*
 * MultiVersion.cpp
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

#include "MultiVersion.hpp"

#include <boost/bind/bind.hpp>
#include <boost/foreach.hpp>

#include <core/Exec.hpp>
#include <shared_core/FilePath.hpp>

#include <core/r_util/RVersionsPosix.hpp>

#include <session/SessionOptions.hpp>
#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionModuleContext.hpp>
#include <session/RVersionSettings.hpp>

#include <session/projects/SessionProjects.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace multi_version {

namespace {

void rVersionToJson(const r_util::RVersion& version,
                    json::Object* pObj)
{
   (*pObj)["version"] = version.number();
   (*pObj)["label"] = version.label();
   (*pObj)["r_home"] = version.homeDir().getAbsolutePath();
   (*pObj)["module"] = version.module();
}

json::Array rVersionsAsJson(const std::string& rVersionsJson)
{
   if (rVersionsJson.empty())
      return json::Array();

   json::Value val;
   if (val.parse(rVersionsJson) ||
       !val.isArray())
   {
      LOG_ERROR_MESSAGE("Could not parse R Versions Json: " + rVersionsJson);
      return json::Array();
   }

   const json::Array& versionsArray = val.getArray();

   std::vector<r_util::RVersion> versions;
   Error error = r_util::rVersionsFromJson(versionsArray, &versions);
   if (error)
   {
      LOG_ERROR(error);
      return json::Array();
   }

   json::Array versionSpecArray;
   BOOST_FOREACH(const r_util::RVersion& version, versions)
   {
      json::Object versionSpecJson;
      rVersionToJson(version, &versionSpecJson);
      versionSpecArray.push_back(versionSpecJson);
   }

   return versionSpecArray;
}

json::Array rVersionsAsJson()
{
   json::Array versionsJson;
   FilePath versionsPath = options().rVersionsPath();
   if (!versionsPath.isEmpty())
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
            rVersionToJson(version, &versionSpecJson);
            versionsJson.push_back(versionSpecJson);
         }

         return versionsJson;
      }
      else
      {
         std::string rVersionsJson = options().getOverlayOption(kRVersionsJson);
         if (rVersionsJson.empty())
         {
            LOG_ERROR(error);
            return versionsJson;
         }
         else
         {
            // could not read versions file - attempt to read versions
            // from json argument
            return rVersionsAsJson(rVersionsJson);
         }
      }
   }
   else
   {
      // no version file specified - attempt to read versions
      // from json argument
      // from json argument
      return rVersionsAsJson(options().getOverlayOption(kRVersionsJson));
   }
}

json::Object rVersionsInfo()
{
   json::Object rVersionsInfoJson;

   // current R version
   rVersionsInfoJson["r_version"] = module_context::rVersion();
   rVersionsInfoJson["r_version_label"] = module_context::rVersionLabel();
   rVersionsInfoJson["r_version_module"] = module_context::rVersionModule();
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

   // default R version label
   // this does not flow from upstream environment variables and is only read from disk
   //
   // in the case where the default version comes from env variables, the user is unable
   // to specify the label (this is only defined in r-versions file), so we do not need
   // to check for its existence in an env var
   std::string defaultRVersionLabel = versionSettings.defaultRVersionLabel();
   rVersionsInfoJson["default_r_version_label"] = defaultRVersionLabel;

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
      verSettings.setProjectLastRVersion(projectDir,
                                         module_context::sharedProjectScratchPath(),
                                         rVersion(), rHomeDir(), rVersionLabel());

      // If there are any launch parameters for this session, copy them to the project's last launch parameters
      json::Value launchParameters = activeSession().launchParameters();
      if (launchParameters.isObject())
         core::writeStringToFile(module_context::sharedProjectScratchPath().completeChildPath("launch-parameters"),
                                 launchParameters.writeFormatted());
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

   std::string rVersion, rVersionHome, rVersionLabel;
   RVersionSettings versionSettings(module_context::userScratchPath(),
         core::FilePath(session::options().getOverlayOption(
                     kSessionSharedStoragePath)));
   versionSettings.readProjectLastRVersion(projectDir,
                                           module_context::sharedProjectScratchPath(),
                                           &rVersion,
                                           &rVersionHome,
                                           &rVersionLabel);

   json::Object versionJson;
   versionJson["version"] = rVersion;
   versionJson["r_home"] = rVersionHome;
   versionJson["label"] = rVersionLabel;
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
