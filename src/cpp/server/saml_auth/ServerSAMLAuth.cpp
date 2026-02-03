/*
 * ServerSAMLAuth.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
 *
 */

#include "ServerSAMLAuth.hpp"
#include "SAMLConstants.hpp"

#include <core/Algorithm.hpp>
#include <core/http/URL.hpp>
#include <core/http/LocalStreamAsyncClient.hpp>
#include <core/http/AsyncConnection.hpp>
#include <core/http/ChunkProxy.hpp>

#include <shared_core/Error.hpp>

#include <server/ServerProcessMonitor.hpp>
#include <server/ServerPaths.hpp>
#include <server/ServerOptionsOverlay.hpp>
#include <server/ServerUriHandlers.hpp>

#include <server/auth/ServerAuthHandler.hpp>
#include <server/auth/ServerAuthCommon.hpp>

#include <server/session/ServerSessionManager.hpp>

#include <server_core/ServerLicense.hpp>

#include "../ServerLoginPages.hpp"
#include "../ServerEnvVars.hpp"
#include "../user_service/UserService.hpp"

#define kServerSamlSecretEnvVar     "RS_SERVER_SAML_SECRET"
#define kServerSamlSocketPathEnvVar "RS_SERVER_SAML_SOCKET_PATH"
#define kServerSamlSocket           "rserver-saml.socket"
#define kAuthSamlSignIn             "auth-saml-sign-in"

using namespace rstudio::core;
using namespace boost::placeholders;

namespace rstudio {
namespace server {
namespace saml_auth {

namespace {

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
   const std::string& templatePath = "templates/saml-auth-sign-in.htm";
   auth::common::signIn(request, pResponse, templatePath, kAuthSamlSignIn);
}

void writeResponse(boost::shared_ptr<http::AsyncConnection> ptrConnection,
                   const http::Response& response)
{
   if (response.contentType() != "application/json")
   {
      ptrConnection->writeResponse(response);
      return;
   }
   
   json::Value samlResponse;
   if (samlResponse.parse(response.body()) ||
      !json::isType<json::Object>(samlResponse) ||
      !samlResponse.getObject().hasMember("attributes") ||
      !samlResponse.getObject().hasMember("state") ||
      !samlResponse.getObject().hasMember("error"))
   {
      LOG_ERROR_MESSAGE("Invalid JSON response for SAML: " + response.body());
      writeError(ptrConnection, LoginState{}, kErrorSamlInvalid);
      return;
   }
   
   json::Object saml = samlResponse.getObject();
   std::string samlError = saml["error"].getString();
   if (!samlError.empty())
   {
      LOG_ERROR_MESSAGE("SAML failed with error: " + samlError);
      writeError(ptrConnection, LoginState{}, kErrorSamlBadStatus);
      return;
   }

   std::string samlState = saml["state"].getString();
   LoginState state = parseLoginState(samlState);
   json::Object attributes = saml["attributes"].getObject();
   std::string usernameAttribute = getServerStringOption(kAuthSamlSpAttributeUsername);
   if (!attributes.hasMember(usernameAttribute))
   {
      LOG_ERROR_MESSAGE("Configured username attribute is not present in the SAML assertion: " + usernameAttribute);
      writeError(ptrConnection, state, kErrorSamlNoUser);
      return;
   }

   std::string username = attributes[usernameAttribute].getString();
   auth::common::rewriteUsernameWithRule(&username);

   if (getServerBoolOption(kUserProvisioningRegisterOnFirstLogin))
   {
      const auto result = user_service::userServiceClient().ensureUser(
         username, attributes, user_service::AuthProtocol::Saml);
      if (!result)
      {
         LOG_ERROR(result.error());
         writeError(ptrConnection, state, kErrorSamlNoUser);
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

   auth::common::doSignIn(ptrConnection->request(),
                          &ptrConnection->response(),
                          username,
                          state.appUri,
                          state.staySignedIn);
   ptrConnection->writeResponse(&ptrConnection->response());
}

void handleSamlError(boost::shared_ptr<core::http::AsyncConnection> pConn,
                     const LoginState& loginState,
                     Error error)
{
   LOG_ERROR(error);
   writeError(pConn, loginState, kErrorSamlInvalid);
}

void proxySamlRequest(boost::shared_ptr<http::AsyncConnection> ptrConnection, const std::string& samlSecret)
{
   // create async client
   boost::shared_ptr<http::LocalStreamAsyncClient> pClient(
    new http::LocalStreamAsyncClient(ptrConnection->ioContext(),
       serverTmpDir().completeChildPath(kServerSamlSocket)));

   pClient->request().assign(ptrConnection->request());
   pClient->request().addHeader("X-Saml-Secret", samlSecret);
   pClient->request().addHeader("X-Saml-Base-Uri", generateCallbackUrl(
                                                         ptrConnection->request(),
                                                         kAuthSamlSpBaseUri,
                                                         "/"));

   // Only use ChunkProxy for endpoints that proxy responses directly (/saml, /saml/metadata).
   // The /saml/acs endpoint returns JSON that must be parsed by writeResponse() so avoid using
   // ChunkProxy for it.
   std::string path = ptrConnection->request().uri();
   bool isAcsEndpoint = path.find("/acs") != std::string::npos;

   if (!isAcsEndpoint)
   {
      const auto chunkProxy = boost::make_shared<http::ChunkProxy>(ptrConnection);
      chunkProxy->proxy(pClient);
   }

   // execute
   pClient->execute(
        boost::bind(writeResponse, ptrConnection, _1),
        boost::bind(handleSamlError, ptrConnection, LoginState{}, _1));
}

void samlSignIn(boost::shared_ptr<core::http::AsyncConnection> pConn)
{
   const http::Request& request = pConn->request();
   http::Response& response = pConn->response();

   // get the state (appUri and remember me)
   LoginState loginState = getLoginState(request, kAuthSamlSignIn);
   std::string state = loginStateToString(loginState);
   if (!auth::common::validateSignIn(request, &response))
   {
      redirectToLoginPage(pConn->request(), &response, loginState.appUri, kErrorServer);
      return;
   }

   // build query string
   core::http::Fields queryParams;
   queryParams.push_back(std::make_pair("state", state));
   std::string queryString;
   core::http::util::buildQueryString(queryParams, &queryString);

   // build url
   std::string url = "/saml?" + queryString;

   // redirect
   response.setMovedTemporarily(request, url);
   pConn->writeResponse();
}

} // anonymous namespace

Error initialize()
{
   // register ourselves as the auth handler if requested
   if (server::getServerBoolOption(kAuthSaml))
   {
      // license check
      if (!server_core::license::isProfessionalEdition())
      {
         LOG_WARNING_MESSAGE(
           "SSO authentication using the " + std::string(kAuthSaml) +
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

      std::string samlSecret = core::system::generateUuid();

      // add uri handlers
      uri_handlers::add("/" kAuthSamlSignIn, samlSignIn);
      uri_handlers::add("/saml", boost::bind(proxySamlRequest, _1, samlSecret));

      // args
      std::vector<std::string> args;
      // Always enable SAML debug logs.
      // They will be written to stdout
      // and captured as INFO log entries.
      args.push_back("--debug");

      core::FilePath metadataPath = getServerPathOption(kAuthSamlMetadataPath);
      if (!metadataPath.isEmpty())
      {
         args.push_back("--idp-metadata-path");
         args.push_back(metadataPath.getAbsolutePath());
      }
      std::string url = getServerStringOption(kAuthSamlMetadataUrl);
      if (!url.empty())
      {
         args.push_back("--idp-metadata-url");
         args.push_back(url);
      }
      std::string entityId = getServerStringOption(kAuthSamlIdpEntityId);
      if (!entityId.empty())
      {
         args.push_back("--idp-entity-id");
         args.push_back(entityId);
      }
      std::string ssoUrl = getServerStringOption(kAuthSamlIdpSsoUrl);
      if (!ssoUrl.empty())
      {
         args.push_back("--idp-sso-url");
         args.push_back(ssoUrl);
      }
      core::FilePath signCert = getServerPathOption(kAuthSamlIdpSignCertPath);
      if (!signCert.isEmpty())
      {
         args.push_back("--idp-signing-cert-path");
         args.push_back(signCert.getAbsolutePath());
      }
      if (getServerBoolOption(kAuthSamlIdpPostBinding))
      {
         args.push_back("--idp-post-binding");
      }
      std::string ssoInit = getServerStringOption(kAuthSamlSsoInitiation);
      if (!ssoInit.empty())
      {
         args.push_back("--sso-initiation");
         args.push_back(ssoInit);
      }
      core::FilePath encryptionKey = getServerPathOption(kAuthSamlSpEncryptionKeyPath);
      if (!encryptionKey.isEmpty())
      {
         args.push_back("--sp-encryption-key-path");
         args.push_back(encryptionKey.getAbsolutePath());
      }
      core::FilePath encryptionCert = getServerPathOption(kAuthSamlSpEncryptionCertPath);
      if (!encryptionKey.isEmpty())
      {
         args.push_back("--sp-encryption-cert-path");
         args.push_back(encryptionCert.getAbsolutePath());
      }
      core::FilePath signingKey = getServerPathOption(kAuthSamlSpSigningKeyPath);
      if (!signingKey.isEmpty())
      {
         args.push_back("--sp-signing-key-path");
         args.push_back(signingKey.getAbsolutePath());
      }
      core::FilePath signingCert = getServerPathOption(kAuthSamlSpSigningCertPath);
      if (!signingCert.isEmpty())
      {
         args.push_back("--sp-signing-cert-path");
         args.push_back(signingCert.getAbsolutePath());
      }
      std::string signingMethod = getServerStringOption(kAuthSamlSpRequestSigningMethod);
      if (!signingMethod.empty())
      {
         args.push_back("--sp-signing-method");
         args.push_back(signingMethod);
      }
      std::string nameIdFormat = getServerStringOption(kAuthSamlSpNameIdFormat);
      if (!nameIdFormat.empty())
      {
         std::string usernameAttribute = getServerStringOption(kAuthSamlSpAttributeUsername);
         if (nameIdFormat == kSamlNameIdFormatTransient && usernameAttribute == kSamlNameId)
         {
             LOG_ERROR_MESSAGE("The username attribute cannot be 'NameID' when the NameIDFormat is 'transient'");
             return Success();
         }
         args.push_back("--sp-name-id-format");
         args.push_back(nameIdFormat);
      }

      // environment
      core::system::Options environment;
      environment.push_back(std::make_pair(
                                 kServerSamlSocketPathEnvVar,
                                 serverTmpDir().completeChildPath(kServerSamlSocket).getAbsolutePath()));
      environment.push_back(std::make_pair(
                                 kServerSamlSecretEnvVar,
                                 samlSecret));                                 

      // forward HTTP proxy environment variables; the SAML executable can make outbound HTTP
      // requests
      env_vars::forwardHttpProxyVars(&environment);

      // register
      FilePath samlPath = getServerPathOption(kAuthSamlBinPath);
      if (!samlPath.exists())
      {
         LOG_ERROR_MESSAGE("SAML binary does not exist at " +
                              samlPath.getAbsolutePath());
         return Success();
      }

      // Execute SAML dry-run to validate the passed settings
      core::system::ProcessOptions options;
      options.environment = environment;
      core::system::ProcessResult result;
      args.push_back("--dry-run");
      Error error = core::system::runProgram(
              samlPath.getAbsolutePath(),
              args,
              "",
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
            LOG_INFO_MESSAGE(samlPath.getFilename() + " " + line);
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
               LOG_WARNING_MESSAGE(samlPath.getFilename() + " " + line);
            }
            else
            {
               LOG_ERROR_MESSAGE(samlPath.getFilename() + " " + line);
            }
         }
      }
      if (result.exitStatus != 0)
      {
         return Success();
      }
      args[args.size() - 1] = "--skip-checks"; // don't repeat dry-run checks

      processMonitor().registerProcess(samlPath,
                                       args,
                                       environment,
                                       false);
   }

   return Success();
}

} // namespace saml_auth
} // namespace server
} // namespace rstudio
