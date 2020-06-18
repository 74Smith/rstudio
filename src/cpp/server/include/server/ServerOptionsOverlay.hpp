/*
 * ServerOptionsOverlay.hpp
 *
 * Copyright (C) 2020 by RStudio, PBC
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

#ifndef SERVER_OPTIONS_OVERLAY_HPP
#define SERVER_OPTIONS_OVERLAY_HPP

#include <string>

#include <server/ServerOptions.hpp>

#define kVerifyInstallationUserOption              "verify-user"
#define kVerifyInstallationTestOption              "verify-test"

#define kServerNginxPathOption                     "server-nginx-path"
#define kServerNginxConfTemplatePathOption         "server-nginx-conf-template-path"
#define kServerNginxConfPathOption                 "server-nginx-conf-path"
#define kServerNginxLdLibraryPathOption            "server-nginx-ld-library-path"
#define kServerNginxAccessLog                      "server-access-log"
#define kServerNginxHttpDirectivesPathOption       "server-nginx-http-directives-path"
#define kServerNginxServerDirectivesPathOption     "server-nginx-server-directives-path"
#define kServerNginxSiteDirectivesPathOption       "server-nginx-site-directives-path"
#define kServerUpstreamVersionPathOption           "server-upstream-version-path"
#define kServerHealthCheckEnabled                  "server-health-check-enabled"
#define kServerLicenseManagerPath                  "server-license-manager-path"
#define kServerBalancerPath                        "server-balancer-path"

#define kServerWorkspacesPath                      "server-workspaces-path"
#define kWorkspacesWwwPath                         "workspaces-www-path"
#define kWwwFrameOrigin                            "www-frame-origin"

#define kServerMultiSession                        "server-multiple-sessions"
#define kServerProjectSharing                      "server-project-sharing"
#define kServerProjectSharingRootDir               "server-project-sharing-root-dir"
#define kServerUserHomePage                        "server-user-home-page"

#define kFilebasePath                              "filebase-path"
#define kRSessionCollabServer                      "rsession-collab-server"
#define kRSessionExecCommand                       "rsession-exec-command"
#define kRSessionNoProfile                         "rsession-no-profile"
#define kRSessionDiagnosticsEnabled                "rsession-diagnostics-enabled"
#define kRSessionDiagnosticsDir                    "rsession-diagnostics-dir"
#define kRSessionDiagnosticsStraceEnabled          "rsession-diagnostics-strace-enabled"
#define kRSessionDiagnosticsLibSegFault            "rsession-diagnostics-libsegfault"

#define kAdminEnabled                              "admin-enabled"
#define kAdminPath                                 "admin-path"
#define kAdminGroup                                "admin-group"
#define kAdminSuperuserGroup                       "admin-superuser-group"

#define kAuthStaySignedIn                          "auth-stay-signed-in"

#define kAuthOpenId                                "auth-openid"
#define kAuthOpenIdBinPath                         "auth-openid-bin-path"
#define kAuthOpenIdBaseUri                         "auth-openid-base-uri"
#define kAuthOpenIdIssuer                          "auth-openid-issuer"
#define kAuthOpenIdClientId                        "auth-openid-client-id"
#define kAuthOpenIdClientSecret                    "auth-openid-client-secret"
#define kAuthOpenIdScopes                          "auth-openid-scopes"
#define kAuthOpenIdUsernameClaim                   "auth-openid-username-claim"

#define kAuthSaml                                  "auth-saml"
#define kAuthSamlBinPath                           "auth-saml-bin-path"
#define kAuthSamlMetadataPath                      "auth-saml-metadata-path"
#define kAuthSamlMetadataUrl                       "auth-saml-metadata-url"
#define kAuthSamlIdpEntityId                       "auth-saml-idp-entity-id"
#define kAuthSamlIdpSsoUrl                         "auth-saml-idp-sso-url"
#define kAuthSamlIdpSignCertPath                   "auth-saml-idp-sign-cert-path"
#define kAuthSamlIdpPostBinding                    "auth-saml-idp-post-binding"
#define kAuthSamlSsoInitiation                     "auth-saml-sso-initiation"
#define kAuthSamlSpBaseUri                         "auth-saml-sp-base-uri"
#define kAuthSamlSpEncryptionKeyPath               "auth-saml-sp-encryption-key-path"
#define kAuthSamlSpEncryptionCertPath              "auth-saml-sp-encryption-cert-path"
#define kAuthSamlSpNameIdFormat                    "auth-saml-sp-name-id-format"
#define kAuthSamlSpAttributeUsername               "auth-saml-sp-attribute-username"

#define kAuthGoogleAccounts                        "auth-google-accounts"
#define kAuthGoogleAccountsForceLogin              "auth-google-accounts-force-login"
#define kAuthGoogleAccountsRedirectBaseUri         "auth-google-accounts-redirect-base-uri"

#define kAuthProxy                                 "auth-proxy"
#define kAuthProxySignInUrl                        "auth-proxy-sign-in-url"
#define kAuthProxySignInDelay                      "auth-proxy-sign-in-delay"
#define kAuthProxyUserHeader                       "auth-proxy-user-header"
#define kAuthProxyUserHeaderRewrite                "auth-proxy-user-header-rewrite"
#define kAuthProxyRequireHmac                      "auth-proxy-require-hmac"

#define kAuthPamSessionsEnabled                    "auth-pam-sessions-enabled"
#define kAuthPamSessionsProfile                    "auth-pam-sessions-profile"
#define kAuthPamSessionsClose                      "auth-pam-sessions-close"
#define kAuthPamSessionsUsePassword                "auth-pam-sessions-use-password"

#define kLauncherPath                              "launcher-path"
#define kLauncherWwwPath                           "launcher-www-path"

#define kSslEnabled                                "ssl-enabled"
#define kSslCertificate                            "ssl-certificate"
#define kSslCertificateKey                         "ssl-certificate-key"
#define kSslProtocols                              "ssl-protocols"
#define kSslRedirectHttp                           "ssl-redirect-http"
#define kSslHsts                                   "ssl-hsts"
#define kSslHstsMaxAge                             "ssl-hsts-max-age"
#define kSslHstsIncludeSubdomains                  "ssl-hsts-include-subdomains"

#define kSpdyEnabled                               "spdy-enabled"
#define kSpdyHeadersComp                           "spdy-headers-comp"
#define kSpdyChunkSizeKb                           "spdy-chunk-size-kb"

#define kRVersionsPath                             "r-versions-path"
#define kServerRVersionsMultiple                   "r-versions-multiple"
#define kServerRVersionsScan                       "r-versions-scan"
#define kServerModulesBinPath                      "modules-bin-path"

#define kServerAclsHelperPath                      "server-acls-helper-path"
#define kSharedStoragePath                         "server-shared-storage-path"

#define kServerLicenseType                         "server-license-type"
#define kServerLicenseRetrySeconds                  "license-retry-seconds"
#define kLicenseTypeLocal                           "local"
#define kLicenseTypeRemote                          "remote"

#define kServerSessionReaperPath                    "rserver-session-reaper"

#define kLauncherAddress                             "launcher-address"
#define kLauncherPort                                "launcher-port"
#define kLauncherUseSsl                              "launcher-use-ssl"
#define kLauncherVerifySslCerts                      "launcher-verify-ssl-certs"
#define kLauncherSessionsEnabled                     "launcher-sessions-enabled"
#define kLauncherDefaultCluster                      "launcher-default-cluster"
#define kLauncherSessionsCallbackAddress             "launcher-sessions-callback-address"
#define kLauncherSessionsCallbackVerifySslCerts      "launcher-sessions-callback-verify-ssl-certs"
#define kLauncherSessionsContainerImage              "launcher-sessions-container-image"
#define kLauncherSessionsContainerRunAsRoot          "launcher-sessions-container-run-as-root"
#define kLauncherSessionsCreateContainerUser         "launcher-sessions-create-container-user"
#define kLauncherSessionsConnectionTimeoutSeconds    "launcher-sessions-connection-timeout-seconds"
#define kLauncherSessionsClusters                    "launcher-sessions-clusters"
#define kLauncherAdhocJobsClusters                   "launcher-adhoc-clusters"
#define kLauncherSessionsContainerImages             "launcher-sessions-container-images"
#define kLauncherAdhocJobsContainerImages            "launcher-adhoc-container-images"
#define kLauncherSessionsForwardContainerEnvironment "launcher-sessions-forward-container-environment"
#define kLauncherSessionsContainerForwardGroups      "launcher-sessions-container-forward-groups"

namespace rstudio {
namespace core {
   class FilePath;
}
}

namespace rstudio {
namespace server {

core::FilePath getServerPathOption(const std::string& name);

std::string getServerStringOption(const std::string& name);

bool getServerBoolOption(const std::string& name);

int getServerIntOption(const std::string& name, int defaultValue);

bool isOptionDefault(const std::string& name);

} // namespace server
} // namespace rstuido

#endif // SERVER_OPTIONS_OVERLAY_HPP

