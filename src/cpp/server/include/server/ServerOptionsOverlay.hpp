/*
 * ServerOptionsOverlay.hpp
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

#ifndef SERVER_OPTIONS_OVERLAY_HPP
#define SERVER_OPTIONS_OVERLAY_HPP

#include <string>

#include <server/ServerOptions.hpp>

#define kServerNginxPathOption               "server-nginx-path"
#define kServerNginxConfTemplatePathOption   "server-nginx-conf-template-path"
#define kServerNginxConfPathOption           "server-nginx-conf-path"

#define kServerAdminEnabled                  "server-admin-enabled"
#define kServerAdminPathOption               "server-admin-path"

#define kAuthGoogleAccounts                  "auth-google-accounts"
#define kAuthRequiredAdminGroup              "auth-required-admin-group"

#define kSslEnabled                          "ssl-enabled"
#define kSslCertificate                      "ssl-certificate"
#define kSslCertificateKey                   "ssl-certificate-key"
#define kSslRedirectHttp                     "ssl-redirect-http"

namespace core {
   class FilePath;
}

namespace server {

core::FilePath getServerPathOption(const std::string& name);

bool getServerBoolOption(const std::string& name);

} // namespace server

#endif // SERVER_OPTIONS_OVERLAY_HPP

