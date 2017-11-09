/*
 * TutorialApi.cpp
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
 *
 */

#include "TutorialApi.hpp"

#include <core/Error.hpp>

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
