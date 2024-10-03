/*
 * OAuthRedirectHandler.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#include <server_core/ServerDatabase.hpp>
#include <core/text/TemplateFilter.hpp>

#include <server/ServerOptions.hpp>

#include "OAuthRedirectHandler.hpp"

using namespace rstudio;
using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace openid_auth {

namespace {

bool getConnectionWithTimeout(boost::shared_ptr<database::IConnection>* pConnection)
{
   return server_core::database::getConnection(
      boost::posix_time::seconds(server::options().dbConnectionTimeout()),
      pConnection);
}

} // anonymous namespace

Error registerOAuthCode(const std::string& state,
                        const std::string& code,
                        boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to register OAuth authorization code: timed out",
                         ERROR_LOCATION);
   }

   // Only one code can be registered per state parameter at a time. However, we
   // don't want to raise an error in the harmless case where a user refreshes
   // the page. So we need to ignore inserts with duplicate state keys.

   // SQLite's PostgreSQL-compatible "ON CONFLICT" syntax (see:
   // https://www.sqlite.org/lang_upsert.html) was not added until 3.24.0, so we
   // use 'INSERT OR IGNORE' to support older versions. At the time of writing
   // this affects only CentOS 7. This should be unified in the future.
   Error error;
   if (connection->driverName() == database::SQLITE_DRIVER)
   {
      database::Query query = connection->query("INSERT OR IGNORE INTO oauth2_state (state, code) "
                                                "VALUES (:state, :code)")
         .withInput(state)
         .withInput(code);
      error = connection->execute(query);
   }
   else
   {
      database::Query query = connection->query("INSERT INTO oauth2_state (state, code) "
                                                "VALUES (:state, :code) "
                                                "ON CONFLICT (state) DO NOTHING")
         .withInput(state)
         .withInput(code);
      error = connection->execute(query);
   }

   if (error)
   {
      error.addProperty("description",
                        "Could not insert an OAuth code into the database");
      return error;
   }

   return Success();
}

Error getOAuthCode(const std::string& state,
                   std::string *pCode,
                   bool* pExists,
                   boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to get OAuth authorization code: timed out",
                         ERROR_LOCATION);
   }

   database::Rowset rows;
   database::Query query = connection->query("SELECT code FROM oauth2_state WHERE state = :state")
         .withInput(state);
   Error error = connection->execute(query, rows);
   if (error)
   {
      error.addProperty("description",
                        "Could not query an OAuth authorization code from the database");
      return error;
   }

   *pExists = false;
   for (const auto& row : rows)
   {
      *pCode = row.get<std::string>(0);
      *pExists = true;
   }

   if (!*pExists)
   {
      return Success();
   }

   // State parameters are single-use only, so we need to expunge the record
   // from the database so future lookups fail.
   query = connection->query("DELETE FROM oauth2_state WHERE state = :state")
      .withInput(state);
   error = connection->execute(query);
   if (error)
   {
      error.addProperty("description",
                        "Cannot purge OAuth authorization code from the database");
      return error;
   }

   return Success();
}

void serveCallbackPage(http::Response *pResponse, 
                       http::status::Code statusCode, 
                       std::string body,
                       bool success = false)
{
   std::ostringstream os;
   std::map<std::string, std::string> vars;
   vars["message_text"] = body;
   vars["result"] = success ? "succeeded" : "failed";
   FilePath callbackPageTemplate = FilePath(server::options().wwwLocalPath()).completeChildPath("oauth_callback.htm");

   Error err = text::renderTemplate(callbackPageTemplate, vars, os);

   pResponse->setStatusCode(statusCode);
   if (err)
   {
      // if we cannot display the page log the error
      // note: this should never happen in a proper deployment
      LOG_ERROR(err);
      pResponse->setContentType("text/plain");
      pResponse->setBody(body);
      return;
   }
   pResponse->setContentType("text/html");
   pResponse->setBodyUnencoded(os.str());
}

void handleOAuthRedirect(const http::Request& request,
                         http::Response *pResponse,
                         boost::shared_ptr<database::IConnection> connection)
{
   const std::string state = request.queryParamValue<std::string>("state", std::string());
   const std::string code = request.queryParamValue<std::string>("code", std::string());
   const std::string error_code = request.queryParamValue<std::string>("error", std::string());

   if (state.empty() || (code.empty() && error_code.empty()))
   {
      serveCallbackPage(pResponse, http::status::BadRequest, "Missing or invalid OAuth authorization code parameters.");
      return;
   }

   // This will write an empty code in the case of an error. We use this to
   // distinguish between "authorisation failed" and "we haven't received the
   // response yet".
   Error error = registerOAuthCode(state, code, connection);
   if (error)
   {
      // This should only happen in the case of database timeouts, so a 503 is
      // appropriate.
      serveCallbackPage(pResponse, http::status::ServiceUnavailable, "Service Unavailable");
      LOG_ERROR(error);
      return;
   }

   if (!error_code.empty())
   {
      // The error_description and error_uri fields are optional, though common
      // in the wild. See https://datatracker.ietf.org/doc/html/rfc6749#section-4.1.2.1
      const std::string desc = request.queryParamValue<std::string>("error_description", std::string());
      const std::string uri = request.queryParamValue<std::string>("error_uri", std::string());

      std::string body = "Authorization failed with code '" + error_code + "'.";
      if (!desc.empty())
      {
         body += "\n\n" + desc;
      }
      if (!uri.empty())
      {
         body += "\n\nURI: " + uri;
      }

      serveCallbackPage(pResponse, http::status::Forbidden, body);
      return;
   }

   serveCallbackPage(pResponse, http::status::Ok, "You may now close this window and return to the Workbench homepage.", true);
}

void handleGetOAuthAuthCode(const http::Request& request,
                            http::Response *pResponse,
                            boost::shared_ptr<database::IConnection> connection)
{
   const std::string state = request.queryParamValue<std::string>("state", std::string());
   if (state.empty())
   {
      pResponse->setStatusCode(http::status::BadRequest);
      return;
   }

   std::string code;
   bool exists;
   Error error = getOAuthCode(state, &code, &exists, connection);
   if (error)
   {
      // This should only happen in the case of database timeouts, so a 503 is
      // appropriate.
      pResponse->setStatusCode(http::status::ServiceUnavailable);
      LOG_ERROR(error);
      return;
   }

   if (!exists)
   {
      pResponse->setStatusCode(http::status::NotFound);
      return;
   }

   if (code.empty())
   {
      // Authorization failed.
      pResponse->setStatusCode(http::status::Forbidden);
      return;
   }

   // When the code exists, send a very simple JSON object to the client.
   pResponse->setBody("{\"code\":\"" + code + "\"}");
   pResponse->setContentType("application/json");
   pResponse->setStatusCode(http::status::Ok);
}

} // namespace openid_auth
} // namespace server
} // namespace rstudio
