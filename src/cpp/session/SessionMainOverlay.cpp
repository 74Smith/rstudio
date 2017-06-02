/*
 * SessionMainOverlay.cpp
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

#include <core/Error.hpp>
#include <core/DateTime.hpp>

#include <session/SessionOptions.hpp>
#include <session/SessionInvalidScope.hpp>
#include <session/SessionRouteLock.hpp>
#include <session/SessionModuleContext.hpp>

#include "modules/overlay/AdminNotification.hpp"

using namespace rstudio::core ;

namespace rstudio {
namespace session {
namespace overlay {

namespace {

void onInit(bool newSession)
{
   // start listening for admin notifications
   // this is done after the session initializes
   // so that we make sure that any ready notifications
   // are only delivered once the session is ready
   session::adminNotificationHandler().start();
}

void onShutdown(boost::function<core::Error()> removeRouteFunction)
{
   Error error = removeRouteFunction();
   if (error)
      LOG_ERROR(error);

   // stop listening for admin notifications
   session::adminNotificationHandler().stop();
}

} // anonymous namespace

Error initialize()
{
   // check for invalid session scope. if we have one then write a sentinel
   // file and exit with an error
   if (options().scopeState() != r_util::ScopeValid)
   {
      // write file
      session::writeInvalidScope(options().sessionContext(),
                                 options().scopeState());

      // exit with error (set expected=true to prevent logging)
      Error error = core::pathNotFoundError(ERROR_LOCATION);
      error.setExpected();
      return error;
   }

   // connect to init event
   module_context::events().afterSessionInitHook.connect(onInit);

   // don't proceed if there is no session route
   if (sessionRoute().empty())
      return Success();

   // acquire session lock
   session::SessionRouteLock routeLock(options().userScratchPath(),
                                       options().sessionScope());

   // acquire the session lock
   Error error = routeLock.acquire();
   if (error)
      return error;

   // verify route (and signup for exit event to remove the route file)
   error = routeLock.verifyRoute();
   if (!error)
      module_context::events().onShutdown.connect(
             boost::bind(onShutdown, routeLock.removeRouteFunction()));

   // return error status
   return error;
}

} // namespace overlay
} // namespace session
} // namespace rstudio
