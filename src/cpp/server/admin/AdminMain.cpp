/*
 * AdminMain.cpp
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

#include <iostream>
#include <stdio.h>

#include <boost/foreach.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <core/CrashHandler.hpp>
#include <shared_core/Error.hpp>
#include <core/Log.hpp>
#include <core/Exec.hpp>
#include <core/ProgramStatus.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/Util.hpp>
#include <core/http/CSRFToken.hpp>
#include <core/system/System.hpp>
#include <core/text/TemplateFilter.hpp>

#include <core/http/HeaderCookieConstantsOverlay.hpp>
#include <core/http/LocalStreamAsyncServer.hpp>

#include <core/system/Environment.hpp>

#include <monitor/MonitorClient.hpp>

#include <admin/AdminUtils.hpp>
#include <admin/AdminRouter.hpp>
#include <admin/AdminOptions.hpp>

#include <admin/dashboard/DashboardPage.hpp>
#include <admin/logs/Logs.hpp>
#include <admin/logs/LogsPage.hpp>
#include <admin/sessions/SessionsPage.hpp>
#include <admin/stats/StatsPage.hpp>
#include <admin/users/Users.hpp>
#include <admin/users/UserPage.hpp>
#include <admin/users/UsersPage.hpp>

#include <admin/AdminConstants.hpp>
#include <server/ServerOptionsOverlay.hpp>

#define kAdmin          "/admin"
#define kAdminUri       kAdmin "/"

using namespace rstudio::admin;
using namespace rstudio::core;
using namespace boost::placeholders;

namespace {

// core http server
boost::scoped_ptr<rstudio::core::http::LocalStreamAsyncServer> s_pHttpServer;

bool pollProcessSupervisor()
{
   rstudio::admin::utils::processSupervisor().poll();
   return true;
}


void pageRequestHandler(const rstudio::admin::PageHandlerFunction& handler,
                        const http::Request& request,
                        http::Response* pResponse)
{

   // first render the page contents
   std::ostringstream ostr;
   Error error = handler(request, ostr);
   if (error)
   {
      if (rstudio::core::isPathNotFoundError(error))
      {
         pResponse->setNotFoundError(request);
      }
      else
      {
         pResponse->setError(error);
      }
      return;
   }

   // process the main page template and return it
   std::string csrfToken = request.cookieValue(kCSRFTokenCookie);
   std::map<std::string,std::string> vars;
   vars["username"] = request.headerValue(kAdminUsernameHeader);
   vars["host"] = request.host();
   vars["page_contents"] = ostr.str();
   vars["csrf_token"] = string_utils::htmlEscape(csrfToken, true /* isAttribute */);
   vars["csrf_token_meta"] = kCSRFTokenCookie;
   vars["enable_config"] = rstudio::admin::options().enableConfigUi() ? "initial" : "none";

   std::ostringstream pageStream;
   FilePath indexTemplate = rstudio::admin::options().wwwPath().completeChildPath("templates/index.html");
   rstudio::core::text::renderTemplate(indexTemplate, vars, pageStream);

   // prevent framing this page
   pResponse->setFrameOptionHeaders(rstudio::admin::options().wwwFrameOrigin());

   // disable caching since CSRF token changes every session
   pResponse->setNoCacheHeaders();

   pResponse->setContentType("text/html");
   pResponse->setCacheableBody(pageStream.str(), request);

}

void defaultRequestHandler(const http::Request& request,
                           http::Response* pResponse)
{
   // common redirects for usability
   std::string uri = request.uri();
   if (uri == kAdmin || uri == kAdminUri)
   {
      pResponse->setMovedTemporarily(request, kAdminUri "dashboard");
   }
   // cacheable file
   else
   {
      std::string file = http::util::pathAfterPrefix(request, kAdminUri);
      FilePath filePath = rstudio::admin::options().wwwPath().completeChildPath(file);

      if (!filePath.exists() ||
          filePath.isDirectory())
      {
         // child path chops off non-existent paths
         // if this is the case, the filePath will be a directory
         pResponse->setNotFoundError(request);
         return;
      }

      // cache external dependencies forever
      if (boost::algorithm::starts_with(file, "external/"))
      {
         pResponse->setCacheForeverHeaders();
         pResponse->setFile(filePath, request);
      }
      else
      {
         pResponse->setCacheableFile(filePath, request);
      }
   }
}

void pageNotFoundHandler(const http::Request& request,
                         http::Response* pResponse)
{
   std::ostringstream os;
   std::map<std::string, std::string> vars;
   vars["request_uri"] = string_utils::jsLiteralEscape(request.uri());
   vars["base_uri"] = string_utils::jsLiteralEscape(request.baseUri(http::BaseUriUse::External));

   FilePath notFoundTemplate = rstudio::admin::options().wwwPath().completeChildPath("404.htm");
   rstudio::core::Error err = rstudio::core::text::renderTemplate(notFoundTemplate, vars, os);

   if (err)
   {
      // if we cannot display the 404 page log the error
      // note: this should never happen in a proper deployment
      LOG_ERROR(err);
   }
   else
   {
      std::string body = os.str();
      pResponse->setContentType("text/html");
      pResponse->setBodyUnencoded(body);
   }

   // set 404 status even if there was an error showing the proper not found page
   pResponse->setStatusCode(rstudio::core::http::status::NotFound);
}

} // anonymous namespace


namespace rstudio {
namespace admin {

// add an async handler for the specified prefix within the admin dir
void addHandler(const std::string& prefix,
                const rstudio::core::http::AsyncUriHandlerFunction& handler)
{
   s_pHttpServer->addHandler(kAdminUri + prefix, handler);
}

// add a blocking handler for the specified prefix within the admin dir
void addBlockingHandler(const std::string& prefix,
                        const rstudio::core::http::UriHandlerFunction& handler)
{
   s_pHttpServer->addBlockingHandler(kAdminUri + prefix, handler);
}


// add a high level page handler (will render it's content inside
// the bootstrap scaffolding for the admin)
void addPageHandler(const std::string& page,
                    const PageHandlerFunction& handler)
{
   addBlockingHandler(page, boost::bind(pageRequestHandler, handler,  _1, _2));
}

void schedulePeriodicWork(const boost::posix_time::time_duration& period,
                          const boost::function<bool()> &execute,
                          bool immediate)
{
   s_pHttpServer->addScheduledCommand(boost::shared_ptr<ScheduledCommand>(
                              new PeriodicCommand(period, execute, immediate)));
}

} // namespace admin
} // namespace rstudio


int main(int argc, char * const argv[]) 
{
   try
   { 
      // initialize log
      const char * const kProgramIdentity = "rserver-admin";
      rstudio::core::log::setProgramId(kProgramIdentity);
      rstudio::core::system::initializeLog(
         kProgramIdentity,
         rstudio::core::log::LogLevel::WARN);

      // ignore SIGPIPE
      Error error = rstudio::core::system::ignoreSignal(rstudio::core::system::SigPipe);
      if (error)
         LOG_ERROR(error);

      // catch unhandled exceptions
      error = rstudio::core::crash_handler::initialize();
      if (error)
         LOG_ERROR(error);

      // read options
      rstudio::admin::Options& options = rstudio::admin::options();
      ProgramStatus status = options.read(argc, argv);
      if ( status.exit() )
         return status.exitCode();


      // create local stream async server
      s_pHttpServer.reset(new http::LocalStreamAsyncServer(
                                              "RStudio Admin",
                                              std::string(),
                                              rstudio::core::FileMode::USER_READ_WRITE));
      error = s_pHttpServer->init(FilePath(system::getenv(kServerAdminSocketPathEnvVar)));
      if (error)
      {
         LOG_ERROR(error);
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      // set page not found handler
      s_pHttpServer->setNotFoundHandler(pageNotFoundHandler);

      // run scheduled commands frequently since our process supervisor
      // will be tied to the server's scheduler
      boost::posix_time::milliseconds schedulerInterval(50);
      s_pHttpServer->setScheduledCommandInterval(schedulerInterval);

      // register log handler
      using namespace rstudio;
      monitor::initializeMonitorClient(core::system::getenv(kMonitorSocketPathEnvVar),
                                       options.monitorSharedSecret(),
                                       s_pHttpServer->ioContext());
      rstudio::core::log::addLogDestination(
         monitor::client().createLogDestination(
            core::system::generateShortenedUuid(),
            rstudio::core::log::LogLevel::WARN,
            kProgramIdentity));

      // perform init
      ExecBlock initBlock;
      initBlock.addFunctions()
         (admin::dashboard::initializeDashboardPage)
         (admin::logs::initialize)
         (admin::logs::initializeLogsPage)
         (admin::users::initialize)
         (admin::users::initializeUserPage)
         (admin::users::initializeUsersPage)
         (admin::sessions::initializeSessionsPage)
         (admin::stats::initializeStatsPage)
      ;
      error = initBlock.execute();
      if (error)
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);

      // add default handler
      s_pHttpServer->addBlockingHandler(kAdmin, defaultRequestHandler);

      // poll the process supervisor periodically
      s_pHttpServer->addScheduledCommand(
         boost::shared_ptr<ScheduledCommand>(new PeriodicCommand(
           schedulerInterval, pollProcessSupervisor, false)));

      // run the server
      error = s_pHttpServer->runSingleThreaded();
      if (error)
      {
         LOG_ERROR(error);
         return rstudio::core::system::exitFailure(error, ERROR_LOCATION);
      }

      return EXIT_SUCCESS;
   }
   CATCH_UNEXPECTED_EXCEPTION
   
   // if we got this far we had an unexpected exception
   return EXIT_FAILURE;
}

