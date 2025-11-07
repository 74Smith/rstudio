/*
 * SessionServerRpcOverlay.cpp
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

#include <shared_core/Error.hpp>

#include <core/http/AsyncServer.hpp>
#include <core/http/CSRFToken.hpp>

#include <server/ServerObject.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/auth/ServerAuthHandler.hpp>
#include <server/session/ServerSessionManager.hpp>

#include <session/projects/SessionProjectSharing.hpp>

#include "../ServerJobLauncher.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace session_rpc {
namespace overlay {

typedef boost::function<void(
   const auth::SecureAsyncUriHandlerFunction&,
   http::AsyncUriHandlerFunction,
   bool,
   boost::shared_ptr<core::http::AsyncConnection>)> ValidationHandler;

ValidationHandler s_validationHandler;
http::AsyncUriHandlerFunction s_invalidRequestHandler;

namespace {   

void disableSharingFilter(core::r_util::SessionLaunchProfile* pProfile)
{
   pProfile->config.environment.push_back(
      std::make_pair<std::string>(kRStudioDisableProjectSharing, "1"));
}

// given a request which has been confirmed to have valid login cookie,
// perform additional validation before invoking the handler
void validationLoginHandler(
      const std::string& username,
      boost::shared_ptr<core::http::AsyncConnection> pConnection,
      auth::SecureAsyncUriHandlerFunction handler)
{
   const core::http::Request& request = pConnection->request();
   if (request.containsHeader(kServerRpcSecretHeader))
   {
      // valid RPC requests should never contain both the RPC secret and the auth cookie
      // so if we get here it is either a bug or possible malicious activity, so log as error
      LOG_ERROR_MESSAGE("Request for " + request.uri() + " contains both RPC secret and auth cookie");
      s_invalidRequestHandler(pConnection);
      return;
   }

   // validate CSRF token by comparing the header token with the cookie. since these RPCs are not
   // serviced by the session itself (which provides CSRF validation via the session's client ID),
   // we take this additional precaution
   std::string headerToken = core::http::getCSRFTokenHeader(request);
   std::string cookieToken = core::http::getCSRFTokenCookie(request);
   if (headerToken.empty())
   {
      LOG_WARNING_MESSAGE("Attempt to request URL " + request.uri() + " without CSRF token");
      s_invalidRequestHandler(pConnection);
   }
   else if (headerToken != cookieToken)
   {
      LOG_WARNING_MESSAGE("Mismatched CSRF tokens in request for " + request.uri() + 
            " (" + headerToken + ", " + cookieToken + ")");
      s_invalidRequestHandler(pConnection);
   }
   else
   {
      handler(username, pConnection);
   }
}

} // anonymous namespace

Error initialize(
   const boost::shared_ptr<http::AsyncServer>& pSessionRpcServer,
   const std::string& sessionSharedSecret,
   ValidationHandler validationHandler,
   http::AsyncUriHandlerFunction invalidRequestHandler)
{
   s_validationHandler = validationHandler;
   s_invalidRequestHandler = invalidRequestHandler;

   bool hasSharedStorage = !getServerPathOption(kSharedStoragePath).isEmpty();
   bool projectSharingEnabled = getServerBoolOption(kServerProjectSharing);

   if (!hasSharedStorage || !projectSharingEnabled)
   {
      // disable project sharing
      sessionManager().addSessionLaunchProfileFilter(disableSharingFilter);
   }

   return Success();
}

void addHandler(
   const std::string& prefix,
   const auth::SecureAsyncUriHandlerFunction& handler,
   bool allowUserAccess)
{
   // check if we allow user access - meaning users do not need special user-hidden RPC
   // secret in order to call the RPC. some administrator protected RPCs should not be
   // invokable by regular users
   if (allowUserAccess)
   {
      // if we're using job launcher sessions, we need to handle RPCs
      // from within the regular http server since sessions will be
      // on different machines - we add the handler to both because
      // at any time, the launcher licensing field could change, and
      // so sessions need to be able to communicate effectively in both
      // launcher and non-launcher modes
      server::server()->addHandler(
         prefix, boost::bind(s_validationHandler,
                             handler,
                             s_invalidRequestHandler,
                             false /*fallbackAllowed*/,
                             _1));
   }
}

void addHttpProxyHandler(
   const std::string& prefix,
   const auth::SecureAsyncUriHandlerFunction& handler)
{
   if (job_launcher::launcherSessionsEnabled(false /*checkLicense*/) ||
          job_launcher::launcherJobsEnabled(job_launcher::JobsEnabledCheck::CHECK_MINIMAL))
      {
         // handle RPCs from the rstudio http server either with RPC secret
         // or login cookie. First invoke the RPC validationHandler, but have
         // it invoke the secureAsyncHttpHandler on failure, which will then do
         // the login-cookie check and if successful, invoke validationLoginHandler to perform
         // additional checks before finally invoking the intended handler!
         auto cookieCheckHandler = [handler](boost::shared_ptr<core::http::AsyncConnection> pConnection)
         {
            auth::secureAsyncHttpHandler(boost::bind(validationLoginHandler, _1, _2, handler))(pConnection);
         };

         server::server()->addHandler(
            prefix, boost::bind(s_validationHandler,
                                handler,
                                cookieCheckHandler,
                                true /*fallbackAllowed*/,
                                _1));
      }
}

} // namespace overlay
} // namespace server_rpc
} // namespace session
} // namespace rstudio