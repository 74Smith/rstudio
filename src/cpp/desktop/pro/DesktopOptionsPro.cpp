/*
 * DesktopOptionsPro.cpp
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

#include <boost/algorithm/string/trim.hpp>

#include "DesktopOptions.hpp"


namespace rstudio {
namespace desktop {

namespace {

// QSettings names
#define kProxy "license.proxy"

core::FilePath getProConfigPath()
{
#ifdef _WIN32
   core::FilePath proConfigPath = core::system::systemSettingsPath("RStudio", false).complete("rdesktop.conf");
#else
   core::FilePath proConfigPath("/etc/rstudio/rdesktop.conf");
#endif
   return proConfigPath;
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
         "generate diagnostics and exit")
      ("disable-renderer-accessibility",
         bool_switch(&disableRendererAccessibility_)->default_value(false),
         "disable accessibility features in rendered")
      ("disable-web-security",
         bool_switch(&disableWebSecurity_)->default_value(false),
         "disable web security for development builds to enable source maps")
      ("no-sandbox",
         bool_switch(&noSandbox_)->default_value(false),
         "disable QtWebEngine sandbox");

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

   FilePath defaultConfigPath = getProConfigPath();
   std::string configFile = defaultConfigPath.exists() ?
                                 defaultConfigPath.absolutePath() : "";
   program_options::OptionsDescription optionsDesc("rstudio-pro", configFile);

   optionsDesc.commandLine.add(diagnostic).add(license);
   optionsDesc.configFile.add(diagnostic).add(license);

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
   ProgramStatus status = program_options::read(optionsDesc, argc, &argv[0], &help);

   // cleanup the raw heap allocations
   std::for_each(argv.begin(), argv.end(), [](char *c) { delete[] c; });

   // terminate if this was a help request
   if (help)
      return ProgramStatus::exitSuccess();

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

} // namespace desktop
} // namespace rstudio
