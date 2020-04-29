/*
 * DesktopOptionsPro.cpp
 *
 * Copyright (C) 2009-18 by RStudio, PBC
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

#include "DesktopOptionsPro.hpp"

#include <core/ProgramOptions.hpp>
#include <core/system/System.hpp>
#include <core/system/Xdg.hpp>

#include <boost/algorithm/string/trim.hpp>

#include "DesktopOptions.hpp"
#include "DesktopWinOptionsPro.hpp"

#define kDesktopConf "rdesktop.conf"

namespace rstudio {
namespace desktop {

namespace {

// QSettings names
#define kProxy "license.proxy"

core::FilePath getProConfigPath()
{
  return core::system::xdg::systemConfigFile(kDesktopConf);
}

} // anonymous namespace

using namespace core;

OptionsPro& optionsPro()
{
   static OptionsPro singleton;
   return singleton;
}

core::ProgramStatus OptionsPro::read(const QStringList& arguments)
{
   using namespace boost::program_options;

   // diagnostic options

   options_description diagnostic("diagnostic");
   diagnostic.add_options()
      ("run-diagnostics",
         bool_switch(&runDiagnostics_)->default_value(false),
         "generate diagnostics and exit");

   // licensing options

   // Our boost version doesn't support boost::optional values, so we do it manually
   // with an initial sentinel value and no default, then later compare results to see
   // if there was a setting supplied. This can be cleaned up when we go to boost 1.65.0+.
   // https://github.com/boostorg/program_options/pull/18

   const std::string kNoString = "set by user";

   std::string licenseServer = kNoString;
   std::string licenseProxy = kNoString;

   options_description license("license");
   license.add_options()
      ("license-proxy",
         value<std::string>(&licenseProxy)->default_value(kNoString),
         "proxy server for license activation")
      ("license-server",
         value<std::string>(&licenseServer)->default_value(kNoString),
         "floating license server hostname")
      ("license-auto",
         value<bool>(&autoDetectLicenseServer_)->default_value(true),
         "auto detect floating license server");

   options_description launcher("launcher");
   launcher.add_options()
      ("session-server",
       value<std::string>(&sessionServer_)->default_value(""),
       "session server to connect on application start")
      ("session-url",
       value<std::string>(&sessionUrl_)->default_value(""),
       "the URL of the session to connect to on application start")
      ("launcher-server-auth-refresh-seconds",
       value<int>(&launcherServerAuthRefreshSeconds_)->default_value(300),
       "amount of seconds between automatic auth refreshes for connected launcher servers")
      ("session-server-connection-timeout-seconds",
       value<int>(&sessionServerConnectionTimeoutSeconds_)->default_value(3),
       "number of seconds to wait when connected to session servers before it is considered timed out")
      ("verify-ssl-certs",
       value<bool>(&verifySslCerts_)->default_value(true),
       "enforce verification of ssl certificates")
      ("use-temp-cookies",
       bool_switch(&useTempCookies_)->default_value(false),
       "whether or not to use temp auth cookies when connecting to the remote session server");

   std::vector<std::string> fileIgnored;
   options_description files("files");
   files.add_options()
      ("file",
       value<std::vector<std::string>>(&fileIgnored)->default_value(std::vector<std::string>(), ""),
       "file(s) to open");

   FilePath defaultConfigPath = getProConfigPath();
   std::string configFile = defaultConfigPath.exists() ?
                                 defaultConfigPath.getAbsolutePath() : "";
   program_options::OptionsDescription optionsDesc("rstudio-pro", configFile);

   optionsDesc.commandLine.add(diagnostic).add(license).add(launcher).add(files);
   optionsDesc.configFile.add(diagnostic).add(license).add(launcher);
   optionsDesc.positionalOptions.add("file", -1);

   // convert from array of QStrings to ye-olde C argc/argv
   std::vector<char *> argv;
   for (const QString& qstr : arguments)
   {
      std::string str = qstr.toUtf8().constData();

      // danger, raw heap allocation, C-string manipulation
      char *arg = new char[str.size() + 1];

      std::copy(str.begin(), str.end(), arg);
      arg[str.size()] = '\0';

      argv.push_back(arg);
   }
   int argc = static_cast<int>(argv.size());

   // read options
   bool help = false;
   std::vector<std::string> ignored;
   ProgramStatus status = program_options::read(optionsDesc, argc, &argv[0], &ignored, &help);

   // cleanup the raw heap allocations
   std::for_each(argv.begin(), argv.end(), [](char *c) { delete[] c; });

   // terminate if this was a help request
   if (help)
      return ProgramStatus::exitSuccess();

#ifdef _WIN32
   readLicenseRegistry(&licenseProxy, &licenseServer);
#endif

   // transfer licensing values to the optional members
   boost::algorithm::trim(licenseProxy);
   if (!licenseProxy.empty() && licenseProxy != kNoString)
   {
      licenseProxy_ = licenseProxy;
   }

   boost::algorithm::trim(licenseServer);
   if (!licenseServer.empty() && licenseServer != kNoString)
   {
      licenseServer_ = licenseServer;
   }

   return status;
}

void OptionsPro::setLicenseProxy(const std::string& proxy)
{
   settings_.setValue(QLatin1Literal(kProxy), QString::fromStdString(proxy));
}

std::string OptionsPro::getLicenseProxy() const
{
   if (licenseProxy_)
      return *licenseProxy_;
   else
      return settings_.value(QLatin1String(kProxy)).toString().toUtf8().constData();
}

bool OptionsPro::adminLicenseProxy() const
{
   return !!licenseProxy_;
}

boost::optional<std::string> OptionsPro::getLicenseServer() const
{
   return licenseServer_;
}

bool OptionsPro::getAutodetectLicenseServer() const
{
   return autoDetectLicenseServer_;
}

std::string OptionsPro::getSessionServer() const
{
   return sessionServer_;
}

std::string OptionsPro::getSessionUrl() const
{
   return sessionUrl_;
}

boost::posix_time::time_duration OptionsPro::getLauncherServerAuthRefreshSeconds() const
{
   if (launcherServerAuthRefreshSeconds_ <= 0)
      return boost::posix_time::pos_infin;

   return boost::posix_time::seconds(launcherServerAuthRefreshSeconds_);
}

boost::posix_time::time_duration OptionsPro::getSessionServerConnectionTimeoutSeconds() const
{
   if (sessionServerConnectionTimeoutSeconds_ <= 0)
      return boost::posix_time::pos_infin;

   return boost::posix_time::seconds(sessionServerConnectionTimeoutSeconds_);
}

bool OptionsPro::verifySslCerts() const
{
   return verifySslCerts_;
}

bool OptionsPro::useTempCookies() const
{
   return useTempCookies_;
}

} // namespace desktop
} // namespace rstudio
