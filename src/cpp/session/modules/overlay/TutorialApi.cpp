/*
 * TutorialApi.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
 *
 */

#include "TutorialApi.hpp"

#include <shared_core/Error.hpp>

#include <session/SessionOptionsOverlay.hpp>
#include <session/SessionModuleContext.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace session {
namespace modules {
namespace tutorial_api {

namespace {

void onSessionInfo(json::Object* pSessionInfo)
{
   json::Object& sessionInfo = *pSessionInfo;
   sessionInfo["tutorial_api_available"] =
        session::options().getBoolOverlayOption(kTutorialApiEnabled);
   sessionInfo["tutorial_api_parent_notify_available"] =
        session::options().getBoolOverlayOption(kTutorialApiParentNotifyEnabled);
   std::string clientOrigin =
         session::options().getOverlayOption(kTutorialApiClientOrigin);
   if (!clientOrigin.empty())
      sessionInfo["tutorial_api_client_origin"] = clientOrigin;

   // When enabled File Pane will display /cloud with a cloud icon and name "Cloud"; for use by rstudio.cloud.
   sessionInfo["cloud_folder_enabled"] = session::options().getBoolOverlayOption(kCloudFolderEnabled);
}

} // anonymous namespace

Error initialize()
{
   using namespace module_context;
   events().onSessionInfo.connect(onSessionInfo);


   return Success();
}

} // namespace tutorial_api
} // namespace modules
} // namespace session
} // namespace rstudio
