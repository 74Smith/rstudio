/*
 * ServerLoginStateStore.cpp
 *
 * Copyright (C) 2023 by Posit Software, PBC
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

#include <core/DateTime.hpp>

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include <server/auth/ServerLoginStateStore.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace auth {
namespace common {

namespace {

bool getConnectionWithTimeout(boost::shared_ptr<database::IConnection>* pConnection)
{
   return server_core::database::getConnection(
      boost::posix_time::seconds(server::options().dbConnectionTimeout()),
      pConnection);
}

} // anonymous namespace

Error storeLoginState(const std::string& appUri,
                      const bool staySignedIn,
                      const boost::posix_time::ptime& expiry,
                      std::string* pStateKey,
                      boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to store login state: timed out",
                         ERROR_LOCATION);
   }

   const std::string stateKey = system::generateUuid(false);
   const std::string expiryStr = date_time::format(expiry, date_time::kIso8601Format);
   database::Query query = connection->query(
      "INSERT INTO login_state (state_key, uri, stay_signed_in, expiration) "
      "VALUES (:state_key, :uri, :stay_signed_in, :expiry)")
      .withInput(stateKey)
      .withInput(appUri)
      .withInput(staySignedIn ? 1 : 0) // SOCI can't handle booleans.
      .withInput(expiryStr);
   Error error = connection->execute(query);
   if (error)
   {
      error.addProperty("description",
                        "Cannot insert login state into the database");
      return error;
   }

   *pStateKey = stateKey;
   return Success();
}

Error verifyLoginState(const std::string& stateKey,
                       std::string* pAppUri,
                       bool* pStaySignedIn,
                       bool* pExists,
                       boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to store login state: timed out",
                         ERROR_LOCATION);
   }

   database::Rowset rows;
   database::Query query = connection->query(
      "SELECT uri, stay_signed_in, expiration "
      "FROM login_state WHERE state_key = :state_key")
         .withInput(stateKey);
   Error error = connection->execute(query, rows);
   if (error)
   {
      error.addProperty("description",
                        "Could not query login state from the database");
      return error;
   }

   *pExists = false;
   for (const auto& row : rows)
   {
      *pAppUri = row.get<std::string>(0);
      *pStaySignedIn = row.get<int>(1) == 1;
      *pExists = true;
   }

   if (!*pExists)
   {
      return Success();
   }

   // State keys are single-use only, so we need to expunge the record from the
   // database so future validation fails.
   query = connection->query("DELETE FROM login_state WHERE state_key = :state")
      .withInput(stateKey);
   error = connection->execute(query);
   if (error)
   {
      error.addProperty("description",
                        "Cannot purge login state from the database");
      return error;
   }

   return Success();
}

} // namespace common
} // namespace auth
} // namespace server
} // namespace rstudio
