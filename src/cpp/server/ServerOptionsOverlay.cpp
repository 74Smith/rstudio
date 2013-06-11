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

#include <boost/regex.hpp>
#include <boost/algorithm/string/trim.hpp>

#include <core/FilePath.hpp>
#include <core/SafeConvert.hpp>
#include <core/FileSerializer.hpp>

#include <core/system/System.hpp>

#include <server/ServerOptions.hpp>
#include <server/ServerOptionsOverlay.hpp>

#include "admin/AdminConstants.hpp"
#include "monitor/MonitorConstants.hpp"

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

   if (pathOption.exists())
   {
      Error error = core::system::realPath(optionValue, &pathOption);
      if (error)
      {
         error.addProperty("path", optionValue);
         LOG_ERROR(error);
      }
   }

   return pathOption;
}


std::string getServerStringOption(const std::string& name)
{
   return boost::algorithm::trim_copy(server::options().getOverlayOption(name));
}

bool getServerBoolOption(const std::string& name)
{
   std::string optionValue = server::options().getOverlayOption(name);
   return boost::algorithm::trim_copy(optionValue) == "1";
}

int getServerIntOption(const std::string& name, int defaultValue)
{
   std::string optionValue = server::options().getOverlayOption(name);
   boost::algorithm::trim(optionValue);
   return safe_convert::stringTo<int>(optionValue, defaultValue);
}

void Options::addOverlayOptions(
                       boost::program_options::options_description* pServer,
                       boost::program_options::options_description* pWWW,
                       boost::program_options::options_description* pRSession,
                       boost::program_options::options_description* pAuth,
                       boost::program_options::options_description* pMonitor)
{
   using namespace boost::program_options;

   pServer->add_options()
      (kServerNginxPathOption,
       value<std::string>(&overlayOptions_[kServerNginxPathOption])
                                          ->default_value("bin/rserver-http"),
       "path to nginx binary")

      (kServerNginxConfTemplatePathOption,
       value<std::string>(&overlayOptions_[kServerNginxConfTemplatePathOption])
                                                   ->default_value("conf"),
       "path to nginx config file templates")

      (kServerNginxConfPathOption,
       value<std::string>(&overlayOptions_[kServerNginxConfPathOption])
                             ->default_value("/var/lib/rstudio-server/conf"),
       "path to nginx config files")
      (kServerNginxLdLibraryPathOption,
       value<std::string>(&overlayOptions_[kServerNginxLdLibraryPathOption])
                               ->default_value(""),
       "ld library path for nginx executable")

      (kAdminEnabled,
       value<std::string>(&overlayOptions_[kAdminEnabled])
                                                 ->default_value("0"),
       "allow access to admin")

      (kAdminPath,
       value<std::string>(&overlayOptions_[kAdminPath])
                                          ->default_value("bin/rserver-admin"),
       "path to admin binary")
      (kAdminRequiredGroup,
       value<std::string>(&overlayOptions_[kAdminRequiredGroup])
                             ->default_value(""),
       "limit admin to users belonging to the specified group")
      (kAdminWwwPath,
       value<std::string>(&overlayOptions_[kAdminWwwPath])
                                          ->default_value("www-admin"),
       "path to www files for admin application");

   pAuth->add_options()
       (kAuthGoogleAccounts,
        value<std::string>(&overlayOptions_[kAuthGoogleAccounts])
                             ->default_value("0"),
        "authenticate users with google accounts")
       (kAuthPamSessionsEnabled,
        value<std::string>(&overlayOptions_[kAuthPamSessionsEnabled])
                             ->default_value("1"),
        "call the PAM session api")
       (kAuthPamSessionsProfile,
        value<std::string>(&overlayOptions_[kAuthPamSessionsProfile])
                             ->default_value("su"),
        "profile to use for PAM sessions")
       (kLauncherPath,
        value<std::string>(&overlayOptions_[kLauncherPath])
                                      ->default_value("bin/rserver-launcher"),
        "path to launcher binary");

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
          "redirect http requests to https")
         (kSpdyEnabled,
          value<std::string>(&overlayOptions_[kSpdyEnabled])->default_value("0"),
          "enable spdy")
         (kSpdyHeadersComp,
          value<std::string>(&overlayOptions_[kSpdyHeadersComp])
                                              ->default_value("0"),
          "spdy header compression level (0-9)")
         ;

   pMonitor->add_options()
         (kMonitorPath,
          value<std::string>(&overlayOptions_[kMonitorPath])
                                         ->default_value("bin/rserver-monitor"),
          "path to monitor binary")
         (kMonitorStderrEnabled,
          value<std::string>(&overlayOptions_[kMonitorStderrEnabled])
                                                      ->default_value("0"),
          "enable logging of metrics to stderr")
         (kMonitorRrdEnabled,
          value<std::string>(&overlayOptions_[kMonitorRrdEnabled])
                                                      ->default_value("1"),
          "enable logging of metrics to rrd")
         (kMonitorRrdPath,
          value<std::string>(&overlayOptions_[kMonitorRrdPath])
                            ->default_value("/var/lib/rstudio-server/rrd"),
         "path to write rrd database files to")
         (kMonitorRrdArchiveOneMinute,
           value<std::string>(&overlayOptions_[kMonitorRrdArchiveOneMinute])
                              ->default_value("43200"),
          "number of minutes to archive metrics")
         (kMonitorRrdArchiveFiveMinute,
            value<std::string>(&overlayOptions_[kMonitorRrdArchiveFiveMinute])
                               ->default_value("25920"),
           "number of minutes to archive metrics")
         (kMonitorRrdArchiveHourly,
           value<std::string>(&overlayOptions_[kMonitorRrdArchiveHourly])
                              ->default_value("8760"),
          "number of hours to archive hourly metrics")
         (kMonitorRrdArchiveDaily,
          value<std::string>(&overlayOptions_[kMonitorRrdArchiveDaily])
                             ->default_value("1825"),
         "number of days to archive daily metrics")
         (kMonitorRrdRrdtoolBinary,
          value<std::string>(&overlayOptions_[kMonitorRrdRrdtoolBinary])
                                                   ->default_value("rrdtool"),
          "path to rrdtool binary")
         (kMonitorGraphiteEnabled,
          value<std::string>(&overlayOptions_[kMonitorGraphiteEnabled])
                                                   ->default_value("0"),
          "enable logging of metrics to graphite")
         (kMonitorGraphiteHost,
          value<std::string>(&overlayOptions_[kMonitorGraphiteHost])
                                                   ->default_value("127.0.0.1"),
          "host to send graphite metrics to")
         (kMonitorGraphitePort,
          value<std::string>(&overlayOptions_[kMonitorGraphitePort])
               ->default_value(
                   safe_convert::numberToString(kMonitorDefaultGraphitePort)),
          "port to send graphite metrics to")
         (kMetricsPath,
          value<std::string>(&overlayOptions_[kMetricsPath])
                                   ->default_value("metrics"),
          "path to metrics script and configuration");
}

bool Options::validateOverlayOptions(std::string* pErrMsg)
{
   bool sslEnabled = getServerBoolOption(kSslEnabled);

   if (sslEnabled)
   {
      if (!validateSslPathOption(kSslCertificate, pErrMsg))
         return false;

      if (!validateSslPathOption(kSslCertificateKey, pErrMsg))
         return false;
   }

   if (getServerBoolOption(kSpdyEnabled))
   {
      if (!sslEnabled)
      {
         *pErrMsg = "The " + std::string(kSpdyEnabled) + " option requires " +
                    "that " + std::string(kSslEnabled) + " also be true";
         return false;
      }
   }

   int spdyHeadersComp = getServerIntOption(kSpdyHeadersComp, -1);
   if (spdyHeadersComp < 0 || spdyHeadersComp > 9)
   {
      *pErrMsg = "Invalid value for " + std::string(kSpdyHeadersComp) +
                 " (must be between 0 and 9)";
      return false;
   }

   // validate that the conditions for using PAM sessions exist, and if
   // they don't then disable PAM sessions
   bool usePamSessions = getServerBoolOption(kAuthPamSessionsEnabled);
   if (usePamSessions)
   {
      // get the pam profile path
      std::string pamProfile = getServerStringOption(kAuthPamSessionsProfile);
      FilePath pamProfilePath = FilePath("/etc/pam.d").childPath(pamProfile);

      // ensure that the profile exists
      if (!pamProfilePath.exists())
      {
         program_options::reportWarning(
           "The " + std::string(kAuthPamSessionsEnabled) + " option"
           " requires the PAM profile " + pamProfilePath.absolutePath() +
           " however that profile does not exist. Disabling support for"
           " PAM sessions.",
           ERROR_LOCATION);
         setOverlayOption(kAuthPamSessionsEnabled, false);
      }
      else
      {
         // ensure that it contains auth sufficient pam_rootok.so
         std::string contents;
         Error error = core::readStringFromFile(pamProfilePath, &contents);
         if (!error)
         {
            boost::regex re("^\\s*auth\\s+sufficient\\s+pam_rootok\\.so");
            if (!boost::regex_search(contents, re))
            {
               program_options::reportWarning(
                 "The " + std::string(kAuthPamSessionsEnabled) + " option"
                 " requires that PAM profile " + pamProfilePath.absolutePath() +
                 " contain an auth directive that allows root to authenticate" +
                 " users without a password (pam_rootok.so). This directive" +
                 " was not found so PAM sessions have been disabled.",
                 ERROR_LOCATION);
               setOverlayOption(kAuthPamSessionsEnabled, false);
            }
         }
         else
         {
            LOG_ERROR(error);
         }
      }

   }

   // validate that integers were provided for monitor options
   int graphitePort = getServerIntOption(kMonitorGraphitePort, -1);
   if (graphitePort <= 0)
   {
      *pErrMsg = "Invalid value for " + std::string(kMonitorGraphitePort) +
                 " (must be an integer)";
      return false;
   }

   int rrdArchiveOneMin = getServerIntOption(kMonitorRrdArchiveOneMinute, -1);
   if (rrdArchiveOneMin <= 0)
   {
      *pErrMsg = "Invalid value for " + std::string(kMonitorRrdArchiveOneMinute) +
                 " (must be an integer)";
      return false;
   }

   int rrdArchiveFiveMin = getServerIntOption(kMonitorRrdArchiveFiveMinute, -1);
   if (rrdArchiveFiveMin <= 0)
   {
      *pErrMsg = "Invalid value for " + std::string(kMonitorRrdArchiveFiveMinute) +
                 " (must be an integer)";
      return false;
   }

   int rrdArchiveHourly = getServerIntOption(kMonitorRrdArchiveHourly, -1);
   if (rrdArchiveHourly <= 0)
   {
      *pErrMsg = "Invalid value for " + std::string(kMonitorRrdArchiveHourly) +
                 " (must be an integer)";
      return false;
   }

   int rrdArchiveDaily = getServerIntOption(kMonitorRrdArchiveDaily, -1);
   if (rrdArchiveDaily <= 0)
   {
      *pErrMsg = "Invalid value for " + std::string(kMonitorRrdArchiveDaily) +
                 " (must be an integer)";
      return false;
   }

   return true;
}

void Options::resolveOverlayOptions()
{
   resolvePath(&overlayOptions_[kServerNginxPathOption]);
   resolvePath(&overlayOptions_[kServerNginxConfTemplatePathOption]);
   resolvePath(&overlayOptions_[kServerNginxConfPathOption]);
   resolvePath(&overlayOptions_[kAdminPath]);
   resolvePath(&overlayOptions_[kAdminWwwPath]);
   resolvePath(&overlayOptions_[kLauncherPath]);
   resolvePath(&overlayOptions_[kMonitorPath]);
   resolvePath(&overlayOptions_[kMetricsPath]);
   resolvePath(&overlayOptions_[kSslCertificate]);
   resolvePath(&overlayOptions_[kSslCertificateKey]);
}


} // namespace server
