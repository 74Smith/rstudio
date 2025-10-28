/*
 * TokenStore.cpp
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

#include <core/DateTime.hpp>
#include <shared_core/SafeConvert.hpp>

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/session/ServerSessionRpc.hpp>

#include <server/gatekeeper/FeatureGating.hpp>
#include <soci/sqlite3/soci-sqlite3.h>

#include "OAuthUtils.hpp"
#include "ServerOpenIDAuth.hpp"
#include "TokenStore.hpp"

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

std::string getTokenEndpoint()
{
   static bool triedDiscovery = false;
   static std::string tokenEndpoint;

   // We only attempt discovery once; if it fails we assume tokens cannot be
   // refreshed.
   if (!triedDiscovery)
   {
      triedDiscovery = true;
      const auto issuer = getServerStringOption(kAuthOpenIdIssuer);
      if (issuer.empty())
      {
         LOG_ERROR(systemError(
             boost::system::errc::invalid_argument,
             "Token refresh requires configuring auth-openid-issuer",
             ERROR_LOCATION));
         return tokenEndpoint;
      }
      Error error = discoverTokenEndpoints(issuer, nullptr, &tokenEndpoint);
      if (error)
      {
         LOG_ERROR(error);
         LOG_WARNING_MESSAGE("Endpoint discovery failed. "
                             "OpenID Connect tokens will not be refreshed.");
      }
      else
      {
         LOG_INFO_MESSAGE("OpenID Connect tokens will be refreshed at " +
                          tokenEndpoint);
      }
   }

   return tokenEndpoint;
}

void maybeRefreshIdentity(const std::string& username, json::Object* pIdentity,
                          boost::shared_ptr<database::IConnection> connection = boost::shared_ptr<database::IConnection>())
{
   json::Object identity = *pIdentity;
   std::string refreshToken;
   json::readObject(identity, "refresh_token", refreshToken);
   if (refreshToken.empty())
   {
      // Nothing to refresh with.
      return;
   }

   std::string expiryStr;
   json::readObject(identity, "expiry", expiryStr);
   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   boost::posix_time::ptime expiry;
   if (date_time::parseUtcTimeFromIso8601String(expiryStr, &expiry) &&
       expiry - now > boost::posix_time::minutes(6))
   {
      // Refreshing with five minutes to spare is a common choice -- even if it
      // is rather arbitrary -- and we add one extra minute of wiggle room to
      // account for clock drift between the sessions and the server (which
      // should itself try to refresh when there are about 5 minutes left).
      return;
   }

   std::string tokenEndpoint = getTokenEndpoint();
   if (tokenEndpoint.empty())
   {
      // No endpoint to refresh against.
      return;
   }

   json::Object result;
   std::string idToken;
   Error error = requestUpdatedToken(tokenEndpoint,
                                     clientSecret().id,
                                     clientSecret().secret,
                                     TokenEndpointAuthMethod::ClientSecretBasic,
                                     refreshToken,
                                     &result);

   // It might be a valid response but have no expiry or updated ID token, in
   // which case it's useless to us and must be a configuration error on the
   // provider side.
   if (!error && (!result.hasMember("id_token") || !result.hasMember("expires_in")))
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Cannot refresh token: received no \"id_token\" or "
                          "\"expires_in\" field in the response from the "
                          "OAuth server",
                          ERROR_LOCATION);
   }

   if (error)
   {
      LOG_ERROR(error);

      // Refresh failed. We erase the existing refresh token to avoid spamming
      // further requests that are (probably) destined to fail as well.
      json::readObject(identity, "token", idToken);
      refreshToken = "";
   }
   else
   {
      json::readObject(result, "id_token", idToken);
      int exp = 0;
      json::readObject(result, "expires_in", exp);
      expiry = now + boost::posix_time::seconds(exp);

      // Some OIDC providers (e.g. AWS Cognito) don't return a new refresh code.
      // In that case, we'll assume we can keep using the existing one.
      if (result.hasMember("refresh_token"))
      {
         json::readObject(result, "refresh_token", refreshToken);
      }
   }

   error = updateStoredToken(username, idToken, expiry, refreshToken);
   if (error)
   {
      LOG_ERROR(error);
      return;
   }

   if (refreshToken.empty())
   {
      return;
   }

   identity["token"] = idToken;
   expiryStr = date_time::format(expiry, date_time::kIso8601Format);
   identity["expiry"] = expiryStr;
   *pIdentity = identity;

   LOG_DEBUG_MESSAGE("Refreshed token for user '" + username +
                     "', next expiry is " + expiryStr);
}

void setRestrictedFeatureResponse(http::Response* pResponse)
{
   json::JsonRpcResponse response;
   response.setResult(false);
   response.setField("detail",
                     gatekeeper::getLicenseTierSimpleWarning(
                        core::gatekeeper::DelegatedCredentials));
   json::setJsonRpcResponse(response, pResponse);
}

void setRestrictedFeatureResponse(http::Response* pResponse, Error* pError)
{
   json::JsonRpcResponse response;
   response.setError(*pError);
   response.setResult(false);
   response.setField("detail",
                     gatekeeper::getLicenseTierSimpleWarning(
                        core::gatekeeper::DelegatedCredentials));
   json::setJsonRpcResponse(response, pResponse);
}

// Helper to get token expiry
boost::posix_time::ptime getTokenExpiry(json::Object& result)
{
   int expiresIn;
   if (result.hasMember("expires_in") && result["expires_in"].isInt())
   {
      expiresIn = result["expires_in"].getInt();
   }
   else
   {
      // In the extremely unlikely event that the OAuth2 server does not provide
      // an expiry time, guess that it is an hour. This is probably better than
      // refusing to handle such tokens entirely.
      expiresIn = 3600;
   }
   return boost::posix_time::second_clock::universal_time() +
            boost::posix_time::seconds(expiresIn);
}

} // anonymous namespace

Error registerAwsRoles(const std::string& username,
                       const std::vector<std::string>& roleArns,
                       const std::string& roleSessionName,
                       boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to register AWS web identity: timed out",
                         ERROR_LOCATION);
   }

   boost::optional<std::string> roleSessionNameStr;
   boost::optional<std::string> roleArnStr;
   if (roleArns.size() != 0)
   {
      roleSessionNameStr = roleSessionName;
      roleArnStr = boost::join(roleArns, "|");
   }

   database::Query updateQuery =
       connection
           ->query("UPDATE licensed_users "
                   "SET aws_role_arn = :role_arn, aws_role_session_name = "
                   ":role_session_name "
                   "WHERE user_name = :un OR posix_name = :pn")
           .withInput(roleArnStr)
           .withInput(roleSessionNameStr)
           .withInput(username)
           .withInput(username);
   Error error = connection->execute(updateQuery);
   if (error)
   {
      error.addProperty("description",
                        "Could not insert an AWS role into the database");
      return error;
   }

   return Success();
}

Error registerAwsWebIdentity(const std::string& username,
                             const std::string& idToken,
                             const std::vector<std::string>& roleArns,
                             const std::string& roleSessionName,
                             const boost::posix_time::ptime& expiry,
                             const std::string& refreshToken,
                             boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to register AWS web identity: timed out",
                         ERROR_LOCATION);
   }

   std::string roleArnStr = boost::join(roleArns, "|");
   std::string expiryStr = date_time::format(expiry, date_time::kIso8601Format);
   database::Query updateQuery =
       connection
           ->query("UPDATE licensed_users "
                   "SET id_token = :id_token, "
                   "refresh_token = :refresh_token, "
                   "token_expiry = :token_expiry, "
                   "aws_role_arn = :aws_role_arn, "
                   "aws_role_session_name = :aws_role_session_name "
                   "WHERE user_name = :un OR posix_name = :pn")
           .withInput(idToken)
           .withInput(refreshToken)
           .withInput(expiryStr)
           .withInput(roleArnStr)
           .withInput(roleSessionName)
           .withInput(username)
           .withInput(username);
   Error error = connection->execute(updateQuery);
   if (error)
   {
      error.addProperty("description",
                        "Could not insert an AWS web identity into the database");
      return error;
   }

   return Success();
}

Error awsWebIdentity(const std::string& username, json::Object* pIdentity,
                     bool* pExists,
                     boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to get AWS web identity: timed out",
                         ERROR_LOCATION);
   }

   database::Rowset rows;
   database::Query selectQuery = connection->query(
      "SELECT id_token, token_expiry, refresh_token, aws_role_arn, aws_role_session_name "
      "FROM licensed_users WHERE (user_name = :un OR posix_name = :pn) "
         "AND aws_role_arn IS NOT NULL AND id_token IS NOT NULL")
         .withInput(username).withInput(username);
   Error error = connection->execute(selectQuery, rows);
   if (error)
   {
      error.addProperty("description",
                        "Could not query a user's tokens from the database");
      return error;
   }

   for (const auto& row : rows)
   {
      const std::string& idToken = row.get<std::string>(0);
      const std::string& expiry = row.get<std::string>(1);
      const std::string& refreshToken = row.get<std::string>(2);
      const std::string& roleArnStr = row.get<std::string>(3);
      const std::string& roleSessionName = row.get<std::string>(4);

      // empty strings mean there is nothing in the database
      if (roleArnStr.size() == 0 || roleSessionName.size() == 0)
      {
         break;
      }

      json::Array roleArns;
      std::vector<std::string> arns;
      boost::split(arns, roleArnStr, boost::is_any_of("|"));
      for (const std::string& arn : arns)
      {
         roleArns.push_back(arn);
      }

      json::Object out;
      out["role_arns"] = roleArns;
      out["role_session_name"] = roleSessionName;
      out["token"] = idToken;
      out["expiry"] = expiry;
      out["refresh_token"] = refreshToken;
      *pIdentity = out;
      *pExists = true;
      return Success();
   }

   *pExists = false;
   return Success();
}

Error registerIdentityToken(const std::string& username,
                            const std::string& idToken,
                            const boost::posix_time::ptime& expiry,
                            const std::string& refreshToken,
                            boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to register AWS web identity: timed out",
                         ERROR_LOCATION);
   }

   std::string expiryStr = date_time::format(expiry, date_time::kIso8601Format);
   database::Query updateQuery =
       connection
           ->query("UPDATE licensed_users "
                   "SET id_token = :id_token, "
                   "refresh_token = :refresh_token, "
                   "token_expiry = :token_expiry "
                   "WHERE user_name = :un OR posix_name = :pn")
           .withInput(idToken)
           .withInput(refreshToken)
           .withInput(expiryStr)
           .withInput(username)
           .withInput(username);
   Error error = connection->execute(updateQuery);
   if (error)
   {
      error.addProperty("description",
                        "Could not insert an identity token into the database");
      return error;
   }

   return Success();
}

Error identityToken(const std::string& username, json::Object* pIdentity,
                    bool* pExists,
                    boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to get identity token: timed out",
                         ERROR_LOCATION);
   }

   database::Rowset rows;
   database::Query selectQuery =
       connection
           ->query("SELECT id_token, token_expiry, refresh_token "
                   "FROM licensed_users WHERE (user_name = :un OR posix_name = :pn) "
                   "AND id_token IS NOT NULL")
           .withInput(username)
           .withInput(username);
   Error error = connection->execute(selectQuery, rows);
   if (error)
   {
      error.addProperty("description",
                        "Could not query a user's tokens from the database");
      return error;
   }

   for (const auto& row : rows)
   {
      const std::string& idToken = row.get<std::string>(0);
      const std::string& expiry = row.get<std::string>(1);
      const std::string& refreshToken = row.get<std::string>(2);

      json::Object out;
      out["token"] = idToken;
      out["expiry"] = expiry;
      out["refresh_token"] = refreshToken;
      *pIdentity = out;
      *pExists = true;
      return Success();
   }

   *pExists = false;
   return Success();
}

Error updateStoredToken(const std::string& username, const std::string& idToken,
                        const boost::posix_time::ptime& expiry,
                        const std::string& refreshToken,
                        boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to update security token: timed out",
                         ERROR_LOCATION);
   }

   std::string expiryStr = date_time::format(expiry, date_time::kIso8601Format);
   database::Query insertQuery =
       connection
           ->query("UPDATE licensed_users "
                   "SET id_token = :id_token, "
                   "refresh_token = :refresh_token, "
                   "token_expiry = :token_expiry "
                   "WHERE user_name = :un OR posix_name = :pn")
           .withInput(idToken)
           .withInput(refreshToken)
           .withInput(expiryStr)
           .withInput(username)
           .withInput(username);
   Error error = connection->execute(insertQuery);
   if (error)
   {
      error.addProperty("description",
                        "Could not update a token in the database");
      return error;
   }

   return Success();
}

Error maybeRegisterIdentity(const std::string& username,
                            const json::Object& openIdResponse,
                            boost::shared_ptr<database::IConnection> connection)
{
   // Note: we *really* want to avoid <json::Object>.getString() and friends
   // here, since they throw an exception on malformed data and may cause the
   // HTTP handler to just return... nothing. Use readObject() defensively
   // instead.

   static const char* malformedErrDesc = "Unexpected JSON response from rserver-openid";

   json::Object claims;
   Error error = json::readObject(openIdResponse, "claims", claims);
   if (error)
   {
      error.addProperty("description", malformedErrDesc);
      return error;
   }

   std::string idToken;
   error = json::readObject(openIdResponse, "id_token", idToken);
   if (error)
   {
      error.addProperty("description", malformedErrDesc);
      return error;
   }

   boost::optional<std::string> refreshToken;
   error = json::readObject(openIdResponse, "refresh_token", refreshToken);
   if (error)
   {
      error.addProperty("description", malformedErrDesc);
      return error;
   }

   // The expiry is a unix timestamp. Required by the OpenID Connect spec:
   // https://openid.net/specs/openid-connect-core-1_0.html#IDToken
   //
   // However, rserver-openid stringifies claims, so we need to do an extra hop
   // here.
   double exp;
   std::string expStr;
   error = json::readObject(claims, "exp", expStr);
   if (error)
   {
      error.addProperty("description", malformedErrDesc);
      return error;
   }
   exp = safe_convert::stringTo(expStr, 0.0);
   boost::posix_time::ptime expiry = date_time::timeFromSecondsSinceEpoch(exp);

   if (!claims.hasMember("aws_role_arn"))
   {
      // No AWS claims -- store just the ID token anyway so that AWS roles can
      // be provided later by the /set_aws_roles RPC mechanism.
      return registerIdentityToken(username, idToken, expiry,
                                   refreshToken ? *refreshToken : "",
                                   connection);
   }

   // We accept either a single ARN or an array of them.
   std::vector<std::string> roleArns;
   if (!claims["aws_role_arn"].isArray())
   {
      std::string roleArn;
      error = json::readObject(claims, "aws_role_arn", roleArn);
      if (error)
      {
         error.addProperty("description", malformedErrDesc);
         return error;
      }
      roleArns.push_back(roleArn);
   }
   else
   {
      error = json::readObject(claims, "aws_role_arn", roleArns);
      if (error)
      {
         error.addProperty("description", malformedErrDesc);
         return error;
      }
   }

   boost::optional<std::string> roleSessionName;
   error = json::readObject(claims, "aws_role_session_name", roleSessionName);
   if (error)
   {
      error.addProperty("description", malformedErrDesc);
      return error;
   }

   return registerAwsWebIdentity(username, idToken, roleArns,
                                 roleSessionName ? *roleSessionName : "", expiry,
                                 refreshToken ? *refreshToken : "",
                                 connection);
}

Error registerOAuthToken(const std::string& username,
                         const std::string& issuer,
                         const std::string& scope,
                         const std::string& accessToken,
                         const boost::posix_time::ptime& expiry,
                         const std::string& refreshToken,
                         boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to register OAuth token: timed out",
                         ERROR_LOCATION);
   }

   Error error;
   std::string expiryStr = date_time::format(expiry, date_time::kIso8601Format);

   // SQLite's PostgreSQL-compatible "UPSERT" syntax (see:
   // https://www.sqlite.org/lang_upsert.html) was not added until 3.24.0, so we
   // have to delete conflicting entries beforehand on older versions. At the
   // time of writing this affects only CentOS 7.
#if SQLITE_VERSION_NUMBER < 3024000
   if (connection->driverName() == database::SQLITE_DRIVER)
   {
      database::Query query = connection->query(
         "DELETE FROM oauth2_tokens "
         "WHERE user_name = :user_name AND issuer = :issuer AND token_scope = :token_scope")
         .withInput(username)
         .withInput(issuer)
         .withInput(scope);
      error = connection->execute(query);
      if (error)
      {
         error.addProperty("description",
                           "Cannot delete an OAuth token from the database");
         return error;
      }

      query = connection->query(
         "INSERT INTO oauth2_tokens (user_name, issuer, access_token, token_scope, token_expiry, refresh_token) "
         "VALUES (:user_name, :issuer, :access_token, :token_scope, :token_expiry, :refresh_token)")
         .withInput(username)
         .withInput(issuer)
         .withInput(accessToken)
         .withInput(scope)
         .withInput(expiryStr)
         .withInput(refreshToken);
      error = connection->execute(query);
   }
   else
   {
      database::Query query = connection->query(
         "INSERT INTO oauth2_tokens (user_name, issuer, access_token, token_scope, token_expiry, refresh_token) "
         "VALUES (:user_name, :issuer, :access_token, :token_scope, :token_expiry, :refresh_token) "
         "ON CONFLICT (user_name, issuer, token_scope) "
         "DO UPDATE SET "
           "access_token = EXCLUDED.access_token, "
           "token_expiry = EXCLUDED.token_expiry, "
           "refresh_token = EXCLUDED.refresh_token")
         .withInput(username)
         .withInput(issuer)
         .withInput(accessToken)
         .withInput(scope)
         .withInput(expiryStr)
         .withInput(refreshToken);
      error = connection->execute(query);
   }
#else
   database::Query query = connection->query(
      "INSERT INTO oauth2_tokens (user_name, issuer, access_token, token_scope, token_expiry, refresh_token) "
      "VALUES (:user_name, :issuer, :access_token, :token_scope, :token_expiry, :refresh_token) "
      "ON CONFLICT (user_name, issuer, token_scope) "
      "DO UPDATE SET "
        "access_token = EXCLUDED.access_token, "
        "token_expiry = EXCLUDED.token_expiry, "
        "refresh_token = EXCLUDED.refresh_token")
      .withInput(username)
      .withInput(issuer)
      .withInput(accessToken)
      .withInput(scope)
      .withInput(expiryStr)
      .withInput(refreshToken);
   error = connection->execute(query);
#endif

   if (error)
   {
      error.addProperty("description",
                        "Could not insert an OAuth token into the database");
      return error;
   }

   return Success();
}

Error oauthToken(const std::string& username,
                 const std::string& issuer,
                 std::string* scope,
                 std::string* token,
                 std::string* refreshToken,
                 boost::posix_time::ptime* expiry,
                 bool* pExists,
                 bool allowRefresh,
                 bool forceRefresh,
                 boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to get OAuth token: timed out",
                         ERROR_LOCATION);
   }

   database::Rowset rows;
   database::Query query = connection->query(
      "SELECT access_token, token_expiry, refresh_token, token_scope FROM oauth2_tokens "
      "WHERE user_name = :user_name AND issuer = :issuer")
      .withInput(username)
      .withInput(issuer);

   if (!scope->empty())
   {
      query = connection->query(
         "SELECT access_token, token_expiry, refresh_token, token_scope FROM oauth2_tokens "
         "WHERE user_name = :user_name AND issuer = :issuer AND token_scope = :scope")
         .withInput(username)
         .withInput(issuer)
         .withInput(*scope);
   }

   Error error = connection->execute(query, rows);
   if (error)
   {
      error.addProperty("description",
                        "Could not query an OAuth token from the database");
      return error;
   }

   *pExists = false;
   for (const auto& row : rows)
   {
      const std::string& expiryStr = row.get<std::string>(1);
      date_time::parseUtcTimeFromIso8601String(expiryStr, expiry);

      *token = row.get<std::string>(0);
      *refreshToken = row.get<std::string>(2);
      *scope = row.get<std::string>(3);
      *pExists = true;
      break;
   }

   // If there's no refresh token, we can't even attempt to refresh and the
   // token might be expired.
   if (!*pExists || !allowRefresh || refreshToken->empty())
      return Success();

   // Only refresh tokens when they are close to expiring, unless forceRefresh is set.
   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   if (!forceRefresh && *expiry - now > boost::posix_time::minutes(6))
   {
      return Success();
   }

   // Attempt to refresh the token with the upstream OAuth provider.
   bool exists = false;
   std::string tokenEndpoint, clientId, clientSecret;
   TokenEndpointAuthMethod tokenEndpointAuthMethod;
   error = oauthClient(issuer, &tokenEndpoint, &clientId, &clientSecret, &tokenEndpointAuthMethod,
                       &exists, connection);
   if (error)
   {
      error.addProperty("description", "Could not refresh OAuth token");
      LOG_ERROR(error);
      return Success();
   }
   if (!exists)
   {
      LOG_ERROR_MESSAGE("No matching OAuth2 client for issuer " + issuer);
      return Success();
   }

   json::Object result;
   error = requestUpdatedToken(tokenEndpoint, clientId, clientSecret, tokenEndpointAuthMethod,
                               *refreshToken, &result);
   if (error)
   {
      error.addProperty("description", "Could not refresh OAuth token");
      LOG_ERROR(error);
      return Success();
   }

   const boost::posix_time::ptime newExpiry = getTokenExpiry(result);
   std::string newToken;
   json::readObject(result, "access_token", newToken);

   // Some providers will send us a new refresh token, some will not.
   std::string newRefreshToken = *refreshToken;
   if (result.hasMember("refresh_token"))
   {
      json::readObject(result, "refresh_token", newRefreshToken);
   }

   // If we don't get a scope back, we defensively assume the original scope.
   //
   // Per the OAuth2 spec for refresh tokens:
   //    scope
   //       OPTIONAL. The scope of the access request as described by
   //       Section 3.3. The requested scope MUST NOT include any scope
   //       not originally granted by the resource owner, and if omitted is
   //       treated as equal to the scope originally granted by the
   //       resource owner.
   // and
   //    If a new refresh token is issued, the refresh token scope MUST be
   //    identical to that of the refresh token included by the client in the
   //    request.
   // Since we do not provide a scope when refreshing, a well-behaved OAuth2
   // provider should return the original scope.
   std::string refreshScope = *scope;
   if (result.hasMember("scope"))
   {
      refreshScope = result["scope"].getString();
   }

   // Write the updated token into the database.
   error = registerOAuthToken(username, issuer, refreshScope, newToken,
                              newExpiry, newRefreshToken, connection);
   if (error)
   {
      error.addProperty("description", "Could not refresh OAuth token");
      LOG_ERROR(error);

      // If we fail to persist the new token, prefer sending an expired token to
      // the user so we don't end up with inconsistent state.
      return Success();
   }

   LOG_DEBUG_MESSAGE("Refreshed OAuth token for user '" + username +
                     "', next expiry is " + to_simple_string(newExpiry));

   *token = newToken;
   *refreshToken = newRefreshToken;
   *scope = refreshScope;
   *expiry = newExpiry;
   return Success();
}

Error clearOAuthTokens(const std::string& username,
                       const std::string& issuer,
                       boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to delete OAuth tokens: timed out",
                         ERROR_LOCATION);
   }

   database::Query query = connection->query(
      "DELETE FROM oauth2_tokens "
      "WHERE user_name = :user_name AND issuer = :issuer")
      .withInput(username)
      .withInput(issuer);
   Error error = connection->execute(query);
   if (error)
   {
      error.addProperty("description",
                        "Cannot delete OAuth tokens from the database");
      return error;
   }

   return Success();
}

Result<json::Array> oauthTokens(const std::string& username,
                                const std::string& issuer,
                                boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return Unexpected(systemError(boost::system::errc::timed_out,
                                    "Failed to get OAuth tokens: timed out",
                                    ERROR_LOCATION));
   }

   database::Rowset rows;
   database::Query query = connection->query(
      "SELECT access_token, token_scope, token_expiry FROM oauth2_tokens "
      "WHERE user_name = :user_name AND issuer = :issuer")
      .withInput(username)
      .withInput(issuer);
   Error error = connection->execute(query, rows);
   if (error)
   {
      error.addProperty("description",
                        "Could not query OAuth tokens from the database");
      return Unexpected(error);
   }

   json::Array tokens;
   for (const auto& row : rows)
   {
      json::Object token;
      token["access_token"] = row.get<std::string>(0);
      token["token_scope"] = row.get<std::string>(1);
      token["token_expiry"] = row.get<std::string>(2);
      tokens.push_back(token);
   }

   return tokens;
}

Error registerOAuthClient(const std::string& issuer,
                          const std::string& tokenUrl,
                          const std::string& clientId,
                          const std::string& clientSecret,
                          const TokenEndpointAuthMethod tokenEndpointAuthMethod,
                          boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to register OAuth client: timed out",
                         ERROR_LOCATION);
   }

   Error error;

   std::string tokenEndpointAuthMethodStr = "client-secret-basic";
   switch(tokenEndpointAuthMethod)
   {
      case TokenEndpointAuthMethod::ClientSecretPost:
         tokenEndpointAuthMethodStr = "client-secret-post";
         break;
      case TokenEndpointAuthMethod::ClientSecretBasic:
         tokenEndpointAuthMethodStr = "client-secret-basic";
         break;
   }

   // SQLite's PostgreSQL-compatible "UPSERT" syntax (see:
   // https://www.sqlite.org/lang_upsert.html) was not added until 3.24.0, so we
   // have to delete conflicting entries beforehand on older versions. At the
   // time of writing this affects only CentOS 7.
#if SQLITE_VERSION_NUMBER < 3024000
   if (connection->driverName() == database::SQLITE_DRIVER)
   {
      database::Query query = connection->query(
         "DELETE FROM oauth2_clients WHERE issuer = :issuer")
         .withInput(issuer);
      error = connection->execute(query);
      if (error)
      {
         error.addProperty("description",
                           "Cannot delete an OAuth client from the database");
         return error;
      }

      query = connection->query(
         "INSERT INTO oauth2_clients (issuer, token_url, client_id, client_secret, token_endpoint_auth_method) "
         "VALUES (:issuer, :token_url, :client_id, :client_secret, :token_endpoint_auth_method)")
         .withInput(issuer)
         .withInput(tokenUrl)
         .withInput(clientId)
         .withInput(clientSecret)
         .withInput(tokenEndpointAuthMethodStr);
      error = connection->execute(query);
   }
   else
   {
      database::Query query = connection->query(
         "INSERT INTO oauth2_clients (issuer, token_url, client_id, client_secret, token_endpoint_auth_method) "
         "VALUES (:issuer, :token_url, :client_id, :client_secret, :token_endpoint_auth_method) "
         "ON CONFLICT (issuer) "
         "DO UPDATE SET "
           "token_url = EXCLUDED.token_url, "
           "client_id = EXCLUDED.client_id, "
           "client_secret = EXCLUDED.client_secret, "
           "token_endpoint_auth_method = EXCLUDED.token_endpoint_auth_method")
         .withInput(issuer)
         .withInput(tokenUrl)
         .withInput(clientId)
         .withInput(clientSecret)
         .withInput(tokenEndpointAuthMethodStr);
      error = connection->execute(query);
   }
#else
   database::Query query = connection->query(
      "INSERT INTO oauth2_clients (issuer, token_url, client_id, client_secret, token_endpoint_auth_method) "
      "VALUES (:issuer, :token_url, :client_id, :client_secret, :token_endpoint_auth_method) "
      "ON CONFLICT (issuer) "
      "DO UPDATE SET "
        "token_url = EXCLUDED.token_url, "
        "client_id = EXCLUDED.client_id, "
        "client_secret = EXCLUDED.client_secret, "
        "token_endpoint_auth_method = EXCLUDED.token_endpoint_auth_method")
      .withInput(issuer)
      .withInput(tokenUrl)
      .withInput(clientId)
      .withInput(clientSecret)
      .withInput(tokenEndpointAuthMethodStr);
   error = connection->execute(query);
#endif

   if (error)
   {
      error.addProperty("description",
                        "Could not insert an OAuth client into the database");
      return error;
   }

   return Success();
}

Error oauthClient(const std::string& issuer,
                  std::string* tokenUrl,
                  std::string* clientId,
                  std::string* clientSecret,
                  TokenEndpointAuthMethod* tokenEndpointAuthMethod,
                  bool* pExists,
                  boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to get OAuth client: timed out",
                         ERROR_LOCATION);
   }

   database::Rowset rows;
   database::Query query = connection->query(
      "SELECT token_url, client_id, client_secret, token_endpoint_auth_method FROM oauth2_clients "
      "WHERE issuer = :issuer")
      .withInput(issuer);
   Error error = connection->execute(query, rows);
   if (error)
   {
      error.addProperty("description",
                        "Could not query an OAuth client from the database");
      return error;
   }
   std::string tokenEndpointAuthMethodStr;
   for (const auto& row : rows)
   {
      *tokenUrl = row.get<std::string>(0);
      *clientId = row.get<std::string>(1);
      *clientSecret = row.get<std::string>(2);
      tokenEndpointAuthMethodStr = row.get<std::string>(3);
      *pExists = true;

      if (tokenEndpointAuthMethodStr == "client-secret-post") //pragma: allowlist secret
      {
         *tokenEndpointAuthMethod = TokenEndpointAuthMethod::ClientSecretPost;
      }
      else
      {
         *tokenEndpointAuthMethod = TokenEndpointAuthMethod::ClientSecretBasic;
      }

      return Success();
   }

   *pExists = false;
   return Success();
}

Error validTokenForIssuer(const std::string& username,
                          const std::string& issuer,
                          std::string* pToken,
                          std::string* pScope,
                          bool* pExists,
                          boost::shared_ptr<database::IConnection> connection)
{
   if (!connection && !getConnectionWithTimeout(&connection))
   {
      return systemError(boost::system::errc::timed_out,
                         "Failed to get OAuth token: timed out",
                         ERROR_LOCATION);
   }

   auto tokensResult = oauthTokens(username, issuer, connection);
   if (!tokensResult)
   {
      return tokensResult.error();
   }

   json::Array tokens = tokensResult.value();

   // iterate through the tokens and find the first one that is not expired
   boost::posix_time::ptime now = boost::posix_time::second_clock::universal_time();
   for (const auto tokenObj : tokens)
   {
      const json::Object token = tokenObj.getObject();
      std::string tokenStr, scopeStr, expiryStr;
      json::readObject(token, "access_token", tokenStr);
      if (tokenStr.empty())
      {
         continue;
      }
      json::readObject(token, "token_scope", scopeStr);
      json::readObject(token, "token_expiry", expiryStr);
      boost::posix_time::ptime expiry;
      if (date_time::parseUtcTimeFromIso8601String(expiryStr, &expiry) &&
          expiry - now > boost::posix_time::minutes(5))
      {
         *pToken = tokenStr;
         *pScope = scopeStr;
         *pExists = true;
         return Success();
      }
   }

   *pExists = false;
   return Success();
}

void handleListAwsRoles(const std::string& username,
                        const http::Request& request,
                        http::Response* pResponse,
                        boost::shared_ptr<database::IConnection> connection)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse AWS Roles RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials, &error))
   {
      setRestrictedFeatureResponse(pResponse, &error);
      return;
   }

   // Allow listing roles for other users from an admin CLI.
   std::string targetUser = username;
   if (username == "root" && rpcRequest.params.getSize() > 0)
   {
      if (rpcRequest.params.getSize() != 1 || !rpcRequest.params[0].isString())
      {
         error = systemError(boost::system::errc::protocol_error,
                             "Missing or invalid RPC parameters", ERROR_LOCATION);
         error.addProperty("user", username);
         json::setJsonRpcError(error, pResponse, true);
         LOG_ERROR(error);
         return;
      }

      targetUser = rpcRequest.params[0].getString();
   }

   json::Object identity;
   bool exists;
   error = awsWebIdentity(targetUser, &identity, &exists, connection);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // If there is no AWS web identity, inform the client via the 'false' result.
   json::JsonRpcResponse response;
   response.setResult(exists);
   if (!exists)
   {
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   response.setField("role_arns", identity["role_arns"]);
   response.setField("role_session_name", identity["role_session_name"]);
   json::setJsonRpcResponse(response, pResponse);
}

void handleSetAwsRoles(const std::string& username,
                       const http::Request& request,
                       http::Response* pResponse,
                       boost::shared_ptr<database::IConnection> connection)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse Set AWS Roles RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   std::vector<std::string> roleArns;
   if (rpcRequest.params.getSize() != 2 ||
       !rpcRequest.params[0].isString() ||
       !rpcRequest.params[1].isArray() ||
       !rpcRequest.params[1].getArray().toVectorString(roleArns))
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Missing or invalid RPC parameters", ERROR_LOCATION);
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // If roleArns is empty, then we're clearing the AWS roles for this user, which we always
   // allow the admin to do, even if the feature isn't supported by license
   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials, &error) && !roleArns.empty())
   {
      setRestrictedFeatureResponse(pResponse, &error);
      return;
   }

   const std::string targetUser = rpcRequest.params[0].getString();
   error = registerAwsRoles(targetUser, roleArns, targetUser, connection);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   json::JsonRpcResponse response;
   response.setResult(true);
   json::setJsonRpcResponse(response, pResponse);
}

void handleGetIdToken(const std::string& username,
                      const http::Request& request,
                      http::Response* pResponse,
                      boost::shared_ptr<database::IConnection> connection)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse ID Token RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials))
   {
      setRestrictedFeatureResponse(pResponse);
      return;
   }

   json::Object identity;
   bool exists;
   error = identityToken(username, &identity, &exists, connection);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // If there is no AWS web identity, inform the client via the 'false' result.
   json::JsonRpcResponse response;
   response.setResult(exists);
   if (!exists)
   {
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   // Opportunistically attempt to refresh tokens that have expired.
   maybeRefreshIdentity(username, &identity, connection);

   response.setField("token", identity["token"]);
   response.setField("expiry", identity["expiry"]);
   json::setJsonRpcResponse(response, pResponse);
}

void handleGetDelegatedAzureToken(const std::string& username,
                                  const http::Request& request,
                                  http::Response* pResponse,
                                  const std::string& tokenEndpoint,
                                  boost::shared_ptr<database::IConnection> connection)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse ID Token RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   if (!gatekeeper::isFeatureAllowed(core::gatekeeper::DelegatedCredentials))
   {
      setRestrictedFeatureResponse(pResponse);
      return;
   }

   if (rpcRequest.params.getSize() != 1 || !rpcRequest.params[0].isString())
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Missing or invalid RPC parameters", ERROR_LOCATION);
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   json::Object identity;
   bool exists;
   error = identityToken(username, &identity, &exists, connection);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // If there is no OIDC identity, inform the client via the 'false' result.
   json::JsonRpcResponse response;
   if (!exists)
   {
      response.setResult(false);
      response.setField("detail",
                        "Workbench is not configured to use Entra ID for sign-in.");
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   std::string refreshToken;
   json::readObject(identity, "refresh_token", refreshToken);
   if (refreshToken.empty())
   {
      // Nothing to refresh with.
      response.setResult(false);
      response.setField("detail",
                        "Workbench is not configured to request Entra ID tokens "
                        "with the 'offline_access' scope during sign-in, so "
                        "delegated tokens are not available. You will need to "
                        "contact an administrator to remedy this.");
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   std::string scope = rpcRequest.params[0].getString();
   if (boost::algorithm::ends_with(scope, "/"))
   {
      scope +=  ".default";
   }
   else
   {
      scope +=  "/.default";
   }

   if (tokenEndpoint.empty())
   {
      // No endpoint to refresh against. Mostly for unit testing.
      error = systemError(boost::system::errc::protocol_error,
                          "No token endpoint provided", ERROR_LOCATION);
      error.addProperty("user", username);
      error.addProperty("scope", scope);
      json::setJsonRpcError(error, pResponse, true);
      return;
   }

   json::Object result;
   error = requestUpdatedToken(tokenEndpoint,
                               clientSecret().id,
                               clientSecret().secret,
                               TokenEndpointAuthMethod::ClientSecretBasic,
                               refreshToken,
                               &result,
                               scope);
   if (error)
   {
      // Treat OAuth2-level errors differently: allow them to be passed down to
      // end users so they can diagnose potential issues.
      if (error.getProperty("oauth2_error_code").empty())
      {
         error.addProperty("user", username);
         error.addProperty("scope", scope);
         response.setError(error);
         json::setJsonRpcResponse(response, pResponse);
         LOG_ERROR(error);
         return;
      }

      // Use a simple heuristic to detect the case of "using SSO but not using
      // Entra ID", which is otherwise difficult to catch. This works because
      // Entra ID does not (to my knowledge) return this error code for this
      // flow, but other OIDC providers usually will.
      if (error.getProperty("oauth2_error_code") == "access_denied")
      {
         response.setField("detail",
                           "Are you sure Workbench is using Entra ID for sign-in?");
      }

      json::Object body;
      body["error"] = error.getProperty("oauth2_error_code");
      body["error_description"] = error.getProperty("oauth2_error_description");
      body["error_uri"] = error.getProperty("oauth2_error_uri");

      response.setResult(false);
      response.setField("oauth2_error", body);
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   // Callers can't use the refresh token, since they don't have access to our
   // client credentials. Remove it so as not to mislead them.
   result.erase("refresh_token");

   response.setResult(true);
   response.setField("token", result);
   json::setJsonRpcResponse(response, pResponse);
}

void handleExchangeOAuthCode(const std::string& username,
                             const http::Request& request,
                             http::Response* pResponse,
                             boost::shared_ptr<database::IConnection> connection)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse exchange OAuth code RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   if (rpcRequest.kwparams.getSize() != 4 ||
       !rpcRequest.kwparams.hasMember("code") ||
       !rpcRequest.kwparams["code"].isString() ||
       !rpcRequest.kwparams.hasMember("code_verifier") ||
       !rpcRequest.kwparams["code_verifier"].isString() ||
       !rpcRequest.kwparams.hasMember("redirect_uri") ||
       !rpcRequest.kwparams["redirect_uri"].isString() ||
       !rpcRequest.kwparams.hasMember("issuer") ||
       !rpcRequest.kwparams["issuer"].isString())
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Missing or invalid RPC parameters", ERROR_LOCATION);
      error.addProperty("user", username);
      error.addProperty("kwparams", rpcRequest.kwparams.write());
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   const std::string code = rpcRequest.kwparams["code"].getString();
   const std::string codeVerifier = rpcRequest.kwparams["code_verifier"].getString();
   const std::string redirectUri = rpcRequest.kwparams["redirect_uri"].getString();
   const std::string issuer = rpcRequest.kwparams["issuer"].getString();

   // Look up the internal OAuth2 client credentials for this issuer.
   std::string endpoint, clientId, clientSecret;
   TokenEndpointAuthMethod tokenEndpointAuthMethod;
   bool exists;
   error = oauthClient(issuer,
                       &endpoint,
                       &clientId,
                       &clientSecret,
                       &tokenEndpointAuthMethod,
                       &exists,
                       connection);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }
   if (!exists)
   {
      error = systemError(boost::system::errc::protocol_error,
                          "No OAuth2 client for issuer " + issuer,
                          ERROR_LOCATION);
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      return;
   }

   json::Object result;
   error = exchangeCodeForToken(endpoint,
                                clientId,
                                clientSecret,
                                tokenEndpointAuthMethod,
                                redirectUri,
                                code,
                                codeVerifier,
                                &result);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   const std::string accessToken = result["access_token"].getString();
   boost::posix_time::ptime expiry = getTokenExpiry(result);
   std::string refreshToken;
   if (result.hasMember("refresh_token"))
   {
      refreshToken = result["refresh_token"].getString();
   }
   std::string scope;
   if (result.hasMember("scope"))
   {
      scope = result["scope"].getString();
   }

   error = registerOAuthToken(username, issuer, scope, accessToken, expiry,
                              refreshToken, connection);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   json::JsonRpcResponse response;
   response.setResult(true);
   response.setField("scope", scope);
   json::setJsonRpcResponse(response, pResponse);
}

void handleGetOAuthToken(const std::string& username,
                         const http::Request& request,
                         http::Response* pResponse,
                         boost::shared_ptr<database::IConnection> connection)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse OAuth token RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   if (rpcRequest.params.getSize() < 2 || rpcRequest.params.getSize() > 3 ||
       !rpcRequest.params[0].isString() || !rpcRequest.params[1].isString())
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Missing or invalid RPC parameters", ERROR_LOCATION);
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // Validate optional force_refresh parameter
   if (rpcRequest.params.getSize() == 3 && !rpcRequest.params[2].isBool())
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Invalid force_refresh parameter: must be boolean",
                          ERROR_LOCATION);
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   const std::string issuer = rpcRequest.params[0].getString();
   std::string scope = rpcRequest.params[1].getString();
   bool forceRefresh = rpcRequest.params.getSize() == 3 ? rpcRequest.params[2].getBool() : false;

   std::string token, refreshToken;
   boost::posix_time::ptime expiry;
   bool exists;
   error = oauthToken(username, issuer, &scope, &token, &refreshToken, &expiry,
                      &exists, true /* allowRefresh */, forceRefresh, connection);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   // If there is no OAuth token for this issuer/scope, inform the client via
   // the 'false' result.
   json::JsonRpcResponse response;
   response.setResult(exists);
   if (!exists)
   {
      json::setJsonRpcResponse(response, pResponse);
      return;
   }

   response.setField("access_token", token);
   response.setField("expiry", date_time::format(expiry, date_time::kIso8601Format));
   json::setJsonRpcResponse(response, pResponse);
}

void handleDeleteOAuthTokens(const std::string& username,
                             const http::Request& request,
                             http::Response* pResponse,
                             boost::shared_ptr<database::IConnection> connection)
{
   const std::string& body = request.body();
   json::JsonRpcRequest rpcRequest;
   Error error = json::parseJsonRpcRequest(body, &rpcRequest);
   if (error)
   {
      error.addProperty("user", username);
      error.addProperty("body", body);
      error.addOrUpdateProperty("description",
                                "Failed to parse delete OAuth tokens RPC request: " + body);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   if (rpcRequest.params.getSize() != 1 || !rpcRequest.params[0].isString())
   {
      error = systemError(boost::system::errc::protocol_error,
                          "Missing or invalid RPC parameters", ERROR_LOCATION);
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   const std::string issuer = rpcRequest.params[0].getString();
   error = clearOAuthTokens(username, issuer, connection);
   if (error)
   {
      error.addProperty("user", username);
      json::setJsonRpcError(error, pResponse, true);
      LOG_ERROR(error);
      return;
   }

   json::JsonRpcResponse response;
   response.setResult(true);
   json::setJsonRpcResponse(response, pResponse);
}

Error registerRpcHandlers()
{
   // For use from the Homepage, no auth cookie required.
   auto listAwsRoles = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleListAwsRoles(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/aws_roles", listAwsRoles);

   // Admin-only endpoint to modify users' AWS roles.
   auto setAwsRoles = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleSetAwsRoles(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHandler("/set_aws_roles", setAwsRoles, false);

   auto getIdToken = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleGetIdToken(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHandler("/id_token", getIdToken);

   auto getDelegatedAzureToken = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleGetDelegatedAzureToken(username, pConn->request(), &pConn->response(), getTokenEndpoint());
      pConn->writeResponse();
   };
   session_rpc::addHandler("/delegated_azure_token", getDelegatedAzureToken);

   auto oauthExchange = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleExchangeOAuthCode(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/oauth_exchange", oauthExchange);

   auto getOAuthToken = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleGetOAuthToken(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/oauth_token", getOAuthToken);

   auto deleteOAuthTokens = [](const std::string& username, boost::shared_ptr<http::AsyncConnection> pConn)
   {
      handleDeleteOAuthTokens(username, pConn->request(), &pConn->response());
      pConn->writeResponse();
   };
   session_rpc::addHttpProxyHandler("/delete_oauth_tokens", deleteOAuthTokens);

   return Success();
}

} // namespace openid_auth
} // namespace server
} // namespace rstudio
