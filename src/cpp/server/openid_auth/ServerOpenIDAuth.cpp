/*
 * ServerOpenIDAuth.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include "ServerOpenIDAuth.hpp"

#include <core/Settings.hpp>
#include <core/Algorithm.hpp>
#include <core/http/URL.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/AsyncConnection.hpp>

#include <core/system/Xdg.hpp>

#include <shared_core/Error.hpp>
#include <shared_core/system/Crypto.hpp>
#include <server_core/http/SecureCookie.hpp>
#include <server_core/ServerKeyObfuscation.hpp>
#include <server_core/ServerLicense.hpp>

#include <server/ServerProcessMonitor.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerAuthCommon.hpp>
#include <server/auth/ServerLoginStateStore.hpp>

#include <server/session/ServerSessionManager.hpp>

#include "../ServerLoginPages.hpp"
#include "../ServerEnvVars.hpp"
#include "OAuthRedirectHandler.hpp"
#include "TokenStore.hpp"
#include "../user_service/UserService.hpp"

#define kServerOpenIdSecretEnvVar     "RS_SERVER_OPENID_SECRET"
#define kServerOpenIdSocketPathEnvVar "RS_SERVER_OPENID_SOCKET_PATH"
#define kServerOpenIdSocket           "rserver-openid.socket"
#define kAuthOpenIdSignIn             "auth-openid-sign-in"
#define kOpenIdSecretFile             "openid-client-secret"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace openid_auth {

ClientSecret& clientSecret()
{
   static ClientSecret instance;

   if (instance.empty())
   {
      FilePath secretFilePath = core::system::xdg::findSystemConfigFile(
            "OpenID secret", kOpenIdSecretFile);
      core::Settings settings;
      Error error = settings.initialize(secretFilePath);
      if (error)
         LOG_ERROR(error);

      instance.id = settings.get("client-id");
      instance.secret = settings.get("client-secret");

      std::string secureKey = core::http::secure_cookie::getKey();
      OBFUSCATE_KEY(secureKey);
      error = core::system::crypto::decryptPassword(secureKey, instance.secret);
      if (error)
      {
         LOG_DEBUG_MESSAGE(error.asString());
         LOG_WARNING_MESSAGE("An unencrypted value is potentially being used for the OpenID client secret. The RStudio Server documentation for OpenID shows how to encrypt this value.");
      }

      if (instance.id.empty())
      {
         LOG_ERROR_MESSAGE("Required field 'client-id' not found in " +
                           secretFilePath.getAbsolutePath());
      }

      if (instance.secret.empty())
      {
         LOG_ERROR_MESSAGE("Required field 'client-secret' not found in " +
                           secretFilePath.getAbsolutePath());
      }
   }

   return instance;
}

namespace {

PidType s_lastPid = 0;

void writeError(boost::shared_ptr<core::http::AsyncConnection> pConn,
                const LoginState& loginState,
                ErrorType error)
{
   http::Response response;
   redirectToLoginPage(pConn->request(), &response, loginState.appUri, error);
   pConn->writeResponse(response);
}

std::string userIdentifierToLocalUsername(const std::string& userIdentifier)
{
   return auth::common::userIdentifierToLocalUsername(userIdentifier);
}

void signIn(const core::http::Request& request,
            core::http::Response* pResponse)
{
   const std::string& templatePath = "templates/openid-auth-sign-in.htm";
   auth::common::signIn(request, pResponse, templatePath, kAuthOpenIdSignIn);
}

void writeResponse(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                   const http::Response& response)
{
   if (response.contentType() != "application/json")
   {
      ptrConnection->writeResponse(response);
      return;
   }
   
   json::Value openIdResponse;
   if (openIdResponse.parse(response.body()) ||
      !json::isType<json::Object>(openIdResponse) ||
      !openIdResponse.getObject().hasMember("claims") ||
      !openIdResponse.getObject().hasMember("state") ||
      !openIdResponse.getObject().hasMember("error"))
   {
      LOG_ERROR_MESSAGE("Invalid JSON response for OpenID: " + response.body());
      writeError(ptrConnection, LoginState{}, kErrorOpenIdInvalid);
      return;
   }
   
   json::Object openId = openIdResponse.getObject();
   std::string openIdError = openId["error"].getString();
   if (!openIdError.empty())
   {
      LOG_ERROR_MESSAGE("OpenID failed with error: " + openIdError);
      writeError(ptrConnection, LoginState{}, kErrorOpenIdBadStatus);
      return;
   }

   std::string openIdState = openId["state"].getString();
   LoginState state;
   bool exists = false;
   Error error = auth::common::verifyLoginState(openIdState, &state.appUri,
                                                &state.staySignedIn, &exists);
   if (error)
   {
      LOG_ERROR(error); // Probably a temporary database issue.
      writeError(ptrConnection, state, kErrorServer);
      return;
   }
   if (!exists)
   {
      LOG_ERROR_MESSAGE("Unknown OAuth2 state: " + openIdState);
      writeError(ptrConnection, state, kErrorOpenIdNoUser);
      return;
   }

   json::Object claims = openId["claims"].getObject();
   std::string usernameClaim = getServerStringOption(kAuthOpenIdUsernameClaim);
   if (!claims.hasMember(usernameClaim))
   {
      LOG_ERROR_MESSAGE("Configured username claim is not present in the OpenID response: " + usernameClaim);
      writeError(ptrConnection, state, kErrorOpenIdNoUser);
      return;
   }

   std::string username = claims[usernameClaim].getString();
   auth::common::rewriteUsernameWithRule(&username);

   if (getServerBoolOption(kUserProvisioningRegisterOnFirstLogin))
   {
      const auto result = user_service::userServiceClient().ensureUser(
          username, claims, user_service::AuthProtocol::OpenId);
      if (!result)
      {
         LOG_ERROR(result.error());
         writeError(ptrConnection, state, kErrorOpenIdNoUser);
         return;
      }
      const auto user = result.value();
      username = user.posixName;
   }
   else
   {
      // transform to local username
      username = auth::handler::userIdentifierToLocalUsername(username);
   }

   bool signedIn = auth::common::doSignIn(ptrConnection->request(),
                                          &ptrConnection->response(),
                                          username,
                                          state.appUri,
                                          state.staySignedIn);

   ptrConnection->writeResponse(&ptrConnection->response());

   // no point persisting tokens if sign-on failed
   if (!signedIn)
   {
      return;
   }

   if (!openId.hasMember("id_token"))
   {
      // This should only happen for developer builds that haven't updated their
      // version of rserver-openid to 0.5.0 or later.
      LOG_WARNING_MESSAGE("Outdated rserver-openid version detected");
      return;
   }

   error = maybeRegisterIdentity(username,
                                 openId,
                                 getServerStringOption(kAuthOpenIdAwsRoleClaim),
                                 getServerStringOption(kAuthOpenIdAwsSessionNameClaim));
   if (error)
   {
      LOG_ERROR(error);
   }
}

void handleOpenIdError(boost::shared_ptr<core::http::AsyncConnection> pConn,
                       const LoginState& loginState,
                       Error error)
{
   LOG_ERROR(error);
   writeError(pConn, loginState, kErrorOpenIdInvalid);
}

void proxyOpenIdRequest(boost::shared_ptr<http::AsyncConnection> ptrConnection, const std::string& openIdSecret)
{
   // create async client
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ptrConnection->ioContext(),
       serverTmpDir().completeChildPath(kServerOpenIdSocket)));

   pClient->request().assign(ptrConnection->request());
   pClient->request().addHeader("X-Openid-Secret", openIdSecret);
   pClient->request().addHeader("X-Openid-Base-Uri", generateCallbackUrl(
                                                         ptrConnection->request(),
                                                         kAuthOpenIdBaseUri,
                                                         "/"));

   // execute
   pClient->execute(
        boost::bind(writeResponse, ptrConnection, _1),
        boost::bind(handleOpenIdError, ptrConnection, LoginState{}, _1));
}

void openIdSignIn(boost::shared_ptr<core::http::AsyncConnection> pConn)
{
   const http::Request& request = pConn->request();
   http::Response& response = pConn->response();

   // get the state (appUri and remember me)
   LoginState loginState = getLoginState(request, kAuthOpenIdSignIn);
   if (!auth::common::validateSignIn(request, &response))
   {
      redirectToLoginPage(pConn->request(), &response, loginState.appUri, kErrorServer);
      return;
   }

   std::string state;
   const boost::posix_time::ptime expiry =
      boost::posix_time::second_clock::universal_time() +
      boost::posix_time::hours(1);
   Error error = auth::common::storeLoginState(loginState.appUri,
                                               loginState.staySignedIn,
                                               expiry, &state);
   if (error)
   {
      LOG_ERROR(error);
      redirectToLoginPage(pConn->request(), &response, loginState.appUri, kErrorServer);
      return;
   }

   // build query string
   core::http::Fields queryParams;
   queryParams.push_back(std::make_pair("state", state));
   std::string queryString;
   core::http::util::buildQueryString(queryParams, &queryString);

   // build url
   std::string url = "/openid?" + queryString;

   // redirect
   response.setMovedTemporarily(request, url);
   pConn->writeResponse();
}

} // anonymous namespace

Error initialize()
{
   Error error = registerRpcHandlers();
   if (error)
   {
      return error;
   }

   // Register URIs for handling generic OAuth redirects.
   auto redirectCallback = [](const http::Request& request, http::Response* pResponse)
   {
      handleOAuthRedirect(request, pResponse);
   };
   auto getAuthCode = [](const http::Request& request, http::Response* pResponse)
   {
      handleGetOAuthAuthCode(request, pResponse);
   };
   uri_handlers::addBlocking("/oauth_redirect_callback", redirectCallback);
   uri_handlers::addBlocking("/oauth_code", getAuthCode);

   // register ourselves as the auth handler if requested
   if (server::getServerBoolOption(kAuthOpenId))
   {
      // license check
      if (!server_core::license::isProfessionalEdition())
      {
         LOG_WARNING_MESSAGE(
           "SSO authentication using the " + std::string(kAuthOpenId) +
           " option has been specified however this version of RStudio"
           " server does not support SSO authentication. Falling back to"
           " standard authentication.");
         return Success();
      }

      // validate user rewrite rule
      auth::common::validateRewriteRule();

      // register auth handlers
      server::auth::handler::Handler handler;
      auth::common::prepareHandler(handler,
                                   signIn,
                                   auth::handler::kSignIn,
                                   userIdentifierToLocalUsername);
      auth::handler::registerHandler(handler);

      std::string openIdSecret = core::system::generateUuid();

      // add uri handlers
      uri_handlers::add("/" kAuthOpenIdSignIn, openIdSignIn);
      uri_handlers::add("/openid", boost::bind(proxyOpenIdRequest, _1, openIdSecret));

      // args
      std::vector<std::string> args;
      // Always enable OpenID debug logs.
      // They will be written to stdout
      // and captured as INFO log entries.
      args.push_back("--debug");

      // Tell the OpenID binary that we'll manage the OAuth2 state ourselves.
      args.push_back("--passthrough-state");

      std::string issuer = getServerStringOption(kAuthOpenIdIssuer);
      if (!issuer.empty())
      {
         args.push_back("--issuer");
         args.push_back(issuer);
      }
      ClientSecret client = clientSecret();
      if (!client.id.empty())
      {
         args.push_back("--client-id");
         args.push_back(client.id);
      }
      if (!client.secret.empty())
      {
         args.push_back("--client-secret");
         args.push_back("-"); // via stdin
      }
      std::string scopes = getServerStringOption(kAuthOpenIdScopes);
      if (!scopes.empty())
      {
         for (std::string scope : core::algorithm::split(scopes, " "))
         {
            args.push_back("--scope");
            args.push_back(scope);
         }
      }

      // environment
      core::system::Options environment;
      environment.push_back(std::make_pair(
                                 kServerOpenIdSocketPathEnvVar,
                                 serverTmpDir().completeChildPath(kServerOpenIdSocket).getAbsolutePath()));
      environment.push_back(std::make_pair(
                                 kServerOpenIdSecretEnvVar,
                                 openIdSecret));

      // forward HTTP proxy environment variables; the OpenID executable can make outbound HTTP
      // requests
      env_vars::forwardHttpProxyVars(&environment);

      // register
      FilePath openIdPath = getServerPathOption(kAuthOpenIdBinPath);
      if (!openIdPath.exists())
      {
         LOG_ERROR_MESSAGE("OpenID binary does not exist at " +
                              openIdPath.getAbsolutePath());
         return Success();
      }

      // Execute OpenID dry-run to validate the passed settings
      core::system::ProcessOptions options;
      options.environment = environment;
      core::system::ProcessResult result;
      args.push_back("--dry-run");
      Error error = core::system::runProgram(
              openIdPath.getAbsolutePath(),
              args,
              client.secret,
              options,
              &result);
      if (error)
      {
          LOG_ERROR(error);
          return Success();
      }

      if (!result.stdOut.empty())
      {
         for (const std::string& line : algorithm::split(result.stdOut, "\n"))
         {
            if (line.empty())
               continue;
            LOG_INFO_MESSAGE(openIdPath.getFilename() + " " + line);
         }
      }
      if (!result.stdErr.empty())
      {
         for (const std::string& line : algorithm::split(result.stdErr, "\n"))
         {
            if (line.empty())
               continue;
            if (line.find("Warning") == 0)
            {
               LOG_WARNING_MESSAGE(openIdPath.getFilename() + " " + line);
            }
            else
            {
               LOG_ERROR_MESSAGE(openIdPath.getFilename() + " " + line);
            }
         }
      }
      if (result.exitStatus != 0)
      {
         return Success();
      }
      args[args.size() - 1] = "--skip-checks"; // don't repeat dry-run checks

      processMonitor().registerProcess(openIdPath,
                                       args,
                                       environment,
                                       false,
                                       [client](core::system::ProcessOperations& process) -> bool
                                       {
                                          // only one write per pid
                                          if (s_lastPid == process.getPid())
                                             return true;

                                          LOG_DEBUG_MESSAGE("Sending secret to rserver-openid with pid: " + std::to_string(process.getPid()) + " s_lastPid: " + std::to_string(s_lastPid));

                                          Error error = process.writeToStdin(client.secret, true);
                                          if (error)
                                          {
                                             LOG_DEBUG_MESSAGE("Error sending secret to rserver-openid with pid: " + std::to_string(process.getPid()));
                                             LOG_ERROR(error);
                                             return false;
                                          }
                                          s_lastPid = process.getPid();
                                          return true;
                                       });
   }

   return Success();
}

} // namespace openid_auth
} // namespace server
} // namespace rstudio
