/*
 * ServerOptionsOverlay.cpp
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

#include <iostream>

#include <boost/algorithm/string/trim.hpp>

#include <core/FilePath.hpp>

#include <core/system/System.hpp>

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

using namespace core ;

namespace server {

namespace {

bool validateSslPathOption(const std::string& name, std::string* pErrMsg)
{
   FilePath path = getServerPathOption(name);
   if (path.empty())
   {
      *pErrMsg = "Required option '" + name + "' not specified";
      return false;
   }

   if (!path.exists())
   {
      *pErrMsg = "Specified '" + name + "' file not found (" +
                  path.absolutePath() + ")";
      return false;
   }

   return true;
}

} // anonymous namespace

FilePath getServerPathOption(const std::string& name)
{
   std::string optionValue = server::options().getOverlayOption(name);
   FilePath pathOption(optionValue);
   if (pathOption.empty())
      return FilePath();


   Error error = core::system::realPath(optionValue, &pathOption);
   if (error)
   {
      error.addProperty("path", optionValue);
      LOG_ERROR(error);
   }

   return pathOption;
}


bool getServerBoolOption(const std::string& name)
{
   std::string optionValue = server::options().getOverlayOption(name);
   return boost::algorithm::trim_copy(optionValue) == "1";
}

void Options::addOverlayOptions(
                       boost::program_options::options_description* pServer,
                       boost::program_options::options_description* pWWW,
                       boost::program_options::options_description* pRSession,
                       boost::program_options::options_description* pAuth)
{
   using namespace boost::program_options;

   pServer->add_options()
      (kServerNginxPathOption,
       value<std::string>(&overlayOptions_[kServerNginxPathOption])
                                          ->default_value("bin/rserver-nginx"),
       "path to nginx binary")

      (kServerNginxConfTemplatePathOption,
       value<std::string>(&overlayOptions_[kServerNginxConfTemplatePathOption])
                                                   ->default_value("conf"),
       "path to nginx config file templates")

      (kServerNginxConfPathOption,
       value<std::string>(&overlayOptions_[kServerNginxConfPathOption])
                             ->default_value("/var/lib/rstudio-server/conf"),
       "path to nginx config files")

      (kServerAdminEnabled,
       value<std::string>(&overlayOptions_[kServerAdminEnabled])
                                                 ->default_value("0"),
       "allow access to admin")

      (kServerAdminPathOption,
       value<std::string>(&overlayOptions_[kServerAdminPathOption])
                                          ->default_value("bin/rserver-admin"),
       "path to admin binary");

   pAuth->add_options()
       (kAuthGoogleAccounts,
        value<std::string>(&overlayOptions_[kAuthGoogleAccounts])
                             ->default_value("0"),
        "authenticate users with google accounts")
         (kAuthRequiredAdminGroup,
         value<std::string>(&overlayOptions_[kAuthRequiredAdminGroup])
                             ->default_value(""),
         "limit admin to users belonging to the specified group");

   pWWW->add_options()
        (kSslEnabled,
         value<std::string>(&overlayOptions_[kSslEnabled])->default_value("0"),
         "enable ssl")
         (kSslCertificate,
          value<std::string>(&overlayOptions_[kSslCertificate])
                             ->default_value(""),
          "path to ssl certificate")
         (kSslCertificateKey,
          value<std::string>(&overlayOptions_[kSslCertificateKey])
                             ->default_value(""),
          "path to ssl certificate key")
         (kSslRedirectHttp,
          value<std::string>(&overlayOptions_[kSslRedirectHttp])
                             ->default_value("0"),
          "redirect http requests to https");

}

bool Options::validateOverlayOptions(std::string* pErrMsg)
{
   if (getServerBoolOption(kSslEnabled))
   {
      if (!validateSslPathOption(kSslCertificate, pErrMsg))
         return false;

      if (!validateSslPathOption(kSslCertificateKey, pErrMsg))
         return false;

      return true;
   }
   else
   {
      return true;
   }
}

void Options::resolveOverlayOptions()
{
   resolvePath(&overlayOptions_[kServerNginxPathOption]);
   resolvePath(&overlayOptions_[kServerNginxConfTemplatePathOption]);
   resolvePath(&overlayOptions_[kServerNginxConfPathOption]);
   resolvePath(&overlayOptions_[kServerAdminPathOption]);
   resolvePath(&overlayOptions_[kSslCertificate]);
   resolvePath(&overlayOptions_[kSslCertificateKey]);
}


} // namespace server
