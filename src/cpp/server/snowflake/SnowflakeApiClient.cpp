/*
 * SnowflakeApiClient.cpp
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

#include "SnowflakeApiClient.hpp"

#include <core/http/Request.hpp>
#include <core/http/Response.hpp>
#include <core/http/URL.hpp>
#include <core/Log.hpp>

using namespace rstudio::core;

namespace rstudio {
namespace server {
namespace snowflake {

SnowflakeApiClient::SnowflakeApiClient(SendRequestFunction sendRequest)
    : sendRequest_(sendRequest)
{
}

Result<json::Array> SnowflakeApiClient::getCurrentAvailableRoles(
   const SnowflakeAccount& account,
   const std::string& token) const
{
   if (token.empty() || account.client.issuer.empty())
   {
      return Unexpected(systemError(
          boost::system::errc::invalid_argument,
          "Token or issuer is empty",
          ERROR_LOCATION));
   }

   json::Object requestBody;
   requestBody["statement"] = "SELECT CURRENT_AVAILABLE_ROLES()";
   requestBody["timeout"] = 60;

   http::Response response;
   Error error = submitRequest(account.client.issuer,
                               token,
                               requestBody.write(),
                               &response);
   if (error)
   {
      return Unexpected(error);
   }

   auto result = getDataFromResponse(response);
   if (!result)
   {
      return Unexpected(result.error());
   }

   json::Array data = result.value();

   // The data field contains an array of an array of strings.
   // The first element of the first array is a JSON string containing the
   // available roles.
   if (data.getSize() != 1)
   {
      return Unexpected(systemError(
          boost::system::errc::not_supported,
          "Snowflake API response contained more than one row, expected one",
          ERROR_LOCATION));
   }
   if (!data[0].isArray())
   {
      return Unexpected(systemError(
          boost::system::errc::not_supported,
          "Snowflake API response is malformed",
          ERROR_LOCATION));
   }

   json::Array row = data[0].getArray();
   if (!row[0].isString())
   {
      return Unexpected(systemError(
          boost::system::errc::not_supported,
          "Snowflake API response is malformed",
          ERROR_LOCATION));
   }

   const auto roles = row[0].getString();
   json::Array roleArray;
   error = roleArray.parse(roles);
   if (error)
   {
      error.addProperty("description",
                        "Snowflake API response contained malformed JSON: " +
                           roles);
      return Unexpected(error);
   }

   return roleArray;
}

/*
 * Snowflake returns the results in the data field of the response body if the
 * statement was executed successfully. The data field contains an array of an
 * array of strings. This function extracts the data field from the response and
 * returns it as a JSON array.
 * See https://docs.snowflake.com/en/developer-guide/sql-api/handling-responses#getting-the-data-from-the-results
*/
Result<json::Array> SnowflakeApiClient::getDataFromResponse(const http::Response& response) const
{
   if (response.statusCode() != http::status::Ok)
   {
      return Unexpected(systemError(boost::system::errc::not_supported,
                                    "Snowflake API request failed: Status " +
                                    std::to_string(response.statusCode()) +
                                    ": " + response.body(),
                                    ERROR_LOCATION));
   }
   
   json::Object result;
   Error error = result.parse(response.body());
   if (error)
   {
      error.addProperty("description", "Snowflake API response contained "
                           "malformed JSON: " + response.body());
      return Unexpected(error);
   }

   if (!result["data"].isArray())
   {
      return Unexpected(systemError(boost::system::errc::not_supported,
                                    "Snowflake API response contained no data",
                                    ERROR_LOCATION));
   }

   return result["data"].getArray();
}

/*
 * Submits a request to the Snowflake API. SQL statements for execution are sent
 * via POST request to the /api/v2/statements/ endpoint.
 * See https://docs.snowflake.com/en/developer-guide/sql-api/submitting-requests
 */
Error SnowflakeApiClient::submitRequest(const std::string& issuer,
                                        const std::string& token,
                                        const std::string& body,
                                        http::Response* pResponse) const
{
   http::Request request;
   
   request.setMethod("POST");
   request.setUri("/api/v2/statements/");

   http::URL url(issuer);
   request.setHost(url.host());

   request.addHeader("Authorization", "Bearer " + token);
   request.addHeader("Content-Type", "application/json");
   request.addHeader("Accept", "application/json");
   request.addHeader("User-Agent", kUserAgent);

   request.setBody(body);

   Error error = sendRequest_(request, pResponse);
   if (error)
   {
      return error;
   }

   return Success();
}

} // namespace snowflake
} // namespace server
} // namespace rstudio
