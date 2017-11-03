/*
 * DesktopOptionsPro.cpp
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

namespace rstudio {
namespace desktop {

namespace {

// seconds to wait between floating license server retries; zero for no retries
const int kServerLicenseRetrySeconds = 0;

#define kLicenseMode "license.mode"
#define kServerLicenseRetry "license.retry"
#define kProxy "license.proxy"
#define kFirstRun "license.firstrun"
#define kEditLicense "--edit-license"

} // anonymous namespace

using namespace core;

OptionsPro& optionsPro()
{
   static OptionsPro singleton;
   return singleton;
}

void OptionsPro::initFromCommandLine(const QStringList& arguments)
{
   for (int i = 1; i < arguments.size(); i++)
   {
      QString arg = arguments.at(i);
      if (arg == QString::fromUtf8(kEditLicense))
         editLicense_ = true;
   }
}

void OptionsPro::setLicenseMode(activation::LicenseMode mode)
{
   settings_.setValue(QString::fromUtf8(kLicenseMode), static_cast<int>(mode));
}

activation::LicenseMode OptionsPro::getLicenseMode() const
{
   int mode = settings_.value(QString::fromUtf8(kLicenseMode),
                              static_cast<int>(activation::LICENSE_UNKNOWN)).toInt();
   if (mode < 0 || mode >= static_cast<int>(activation::LICENSE_MAX))
      mode = static_cast<int>(activation::LICENSE_UNKNOWN);
   return static_cast<activation::LicenseMode>(mode);
}

void OptionsPro::setLicenseServerRetrySeconds(int seconds)
{
   settings_.setValue(QString::fromUtf8(kServerLicenseRetry), seconds);
}

int OptionsPro::getLicenseServerRetrySeconds() const
{
   return settings_.value(QString::fromUtf8(kServerLicenseRetry),
                          kServerLicenseRetrySeconds).toInt();
}

void OptionsPro::setLicenseProxy(const std::string& proxy)
{
   settings_.setValue(QString::fromUtf8(kProxy), QString::fromUtf8(proxy.c_str()));
}

std::string OptionsPro::getLicenseProxy() const
{
   return settings_.value(QString::fromUtf8(kProxy)).toString().toUtf8().constData();
}

void OptionsPro::setFirstRun(bool firstRun)
{
   settings_.setValue(QString::fromUtf8(kFirstRun), firstRun);
}

bool OptionsPro::getFirstRun() const
{
   return settings_.value(QString::fromUtf8(kFirstRun), true).toBool();
}

bool OptionsPro::editLicense() const
{
   return editLicense_;
}

} // namespace desktop
} // namespace rstudio
