/*
 * DesktopActivationOverlay.cpp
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

#include "DesktopActivationOverlay.hpp"

#include <QMessageBox>
#include <QPushButton>

#include <boost/bind.hpp>

#include <core/activation/Activation.hpp>
#include <core/Error.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/system/ShellUtils.hpp>

#include "DesktopUtils.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {
namespace activation {

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

// TODO (gary) provide a way to change this for troubleshooting purposes?
// TODO (gary) what's a reasonable default?
const int kServerLicenseRetrySeconds = 30;

#define kServerLicenseType                   "server-license-type"
#define kServerLicenseRetrySeconds           "license-retry-seconds"
#define kLicenseTypeLocal                    "local"
#define kLicenseTypeRemote                   "remote"
#define kLicenseErrorTitle                   "RStudio Pro"

} // anonymous namespace

DesktopActivation& activation()
{
   static DesktopActivation singleton;
   return singleton;
}

DesktopActivation::DesktopActivation() :
      pLicenseManagerProcess_(NULL),
      initialLicense_(false)
{
}

bool DesktopActivation::allowProductUsage()
{
   return core::activation::allowProductUsage(kGracePeriodDays);
}

std::string DesktopActivation::activationStateMessage()
{
   return core::activation::currentLicenseStateMessage(kGracePeriodDays, kWarningWindowDays);
}

std::string DesktopActivation::licenseStateMessage()
{
   return core::activation::currentLicenseStateMessage(0, 16000);
}

bool DesktopActivation::getInitialLicense(const core::FilePath& installPath, bool devMode)
{
   // TODO (gary)
   // look for user's licensing settings, if not found, look for default config file
   // and seed the licensing settings; if that's not found, then try auto-discover of
   // licensing server; if all that fails, then show licensing UI so user can choose
   // between manual entry of licensing server location or entering a license key (plus
   // proxy details)

   if (initialLicense_)
   {
      // Only call once
      std::string message = "Unexpected error during initialization.";
      LOG_ERROR_MESSAGE(message);
      core::activation::setLicenseExpired();
      QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Critical),
                           QString::fromUtf8(kLicenseErrorTitle),
                           QString::fromUtf8(message.c_str()));
      errorMsg.addButton(new QPushButton(QString::fromUtf8("Close")),
                         QMessageBox::AcceptRole);
      errorMsg.exec();
      return false;
   }

   FilePath activationPath;

   if (devMode)
   {
      FilePath currentPath = FilePath::safeCurrentPath(installPath);
      activationPath = currentPath.complete("activation/license-manager");
   }

   if (activationPath.empty())
   {
      // check for running in a bundle
      if (installPath.complete("Info.plist").exists())
      {
         activationPath = installPath.complete("MacOS/license-manager");
      }
      else
      {
         activationPath = installPath.complete("bin/license-manager");
      }
   }
   core::system::fixupExecutablePath(&activationPath);
   licenseManagerPath_ = activationPath;
   initialLicense_ = true;

   // if the license manager doesn't exist then we are unlicensed
   if (!licenseManagerPath_.exists())
   {
      std::string message = "Required product component not found.";
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE(message);
      QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Critical),
                           QString::fromUtf8(kLicenseErrorTitle),
                           QString::fromUtf8(message.c_str()));
      errorMsg.addButton(new QPushButton(QString::fromUtf8("Close")),
                         QMessageBox::AcceptRole);
      errorMsg.exec();
      return false;
   }
   
   if (!core::activation::initialize(licenseManagerPath_, true /*userspace*/))
   {
      std::string message = "Unable to initialize license.";
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE(message);
      QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Critical),
                           QString::fromUtf8(kLicenseErrorTitle),
                           QString::fromUtf8(message.c_str()));
      errorMsg.addButton(new QPushButton(QString::fromUtf8("Close")),
                         QMessageBox::AcceptRole);
      errorMsg.exec();
      return false;
   }

   // TODO (gary) read license type from settings, if not found, try auto-detect, if
   // still not found, bring up license configuration UI. For now, just doing
   // local activation
   std::string licenseType;
   if (licenseType.empty() || licenseType == kLicenseTypeLocal)
   {
      updateLicenseState();

      // schedule periodic additional updates
      updateLicenseTimer_.reset(new QTimer());
      connect(updateLicenseTimer_.get(), SIGNAL(timeout()), this, SLOT(onUpdateLicenseState()));
      updateLicenseTimer_->start(12 * 60 * 60 * 1000);
   }
   else if (licenseType == kLicenseTypeRemote)
   {
      // acquire our initial lease on the floating license
      acquireLicense();
   }
   else
   {
      std::string message = "Unsupported license type [";
      message += licenseType;
      message += "].";

      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE(message);
      QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Critical),
                           QString::fromUtf8(kLicenseErrorTitle),
                           QString::fromUtf8(message.c_str()));
      errorMsg.addButton(new QPushButton(QString::fromUtf8("Close")),
                         QMessageBox::AcceptRole);
       errorMsg.exec();
       return false;
   }

   if (!allowProductUsage())
   {
      std::string message = activationStateMessage();
      if (message.empty())
         message = "No RStudio Pro License found.";
      QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Critical),
                           QString::fromUtf8(kLicenseErrorTitle),
                           QString::fromUtf8(message.c_str()));
      errorMsg.addButton(new QPushButton(QString::fromUtf8("Close")),
                         QMessageBox::AcceptRole);
      errorMsg.exec();
      return false;
   }

   // TODO (gary) remove this temporary diagnostic, and surface this message in the
   // Gwt UI status bar
   if (!activationStateMessage().empty())
   {
      QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Critical),
                           QString::fromUtf8(kLicenseErrorTitle),
                           QString::fromUtf8(activationStateMessage().c_str()));
      errorMsg.addButton(new QPushButton(QString::fromUtf8("Close")),
                         QMessageBox::AcceptRole);
      errorMsg.exec();
   }
   return true;
}

void DesktopActivation::acquireLicense()
{
   // Floating license server keeps running once started. We supply a function to
   // perform the startup.
   core::activation::acquireLicense(
      licenseManagerPath_,
      kServerLicenseRetrySeconds,
      boost::bind(&DesktopActivation::runLicenseManager, this, _1, _2, _3, _4));
}

// adapter from Qt Process Handling to core::activation::RunProgramFunction
core::Error DesktopActivation::runLicenseManager(
      const std::string& exe,
      const std::vector<std::string>& args,
      const core::system::ProcessOptions& options,
      const core::system::ProcessCallbacks& cb)
{
   if (pLicenseManagerProcess_)
   {
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE("Trying to start duplicate activation utility");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }
   pLicenseManagerProcess_ = new QProcess();
   pLicenseManagerProcess_->setProcessChannelMode(QProcess::SeparateChannels);
   // TODO (gary) flesh this out
   // pLicenseManagerProcess_->start(QString::fromUtf8(exe.c_str()), argList);
   // connect slots for exit, output ready to read
   connect(pLicenseManagerProcess_,
                         SIGNAL(finished(int, QProcess::ExitStatus)),
                         this, SLOT(onLicenseManagerExited(int, QProcess::ExitStatus)));
   return Success();
}

bool DesktopActivation::updateLicenseState()
{
   return core::activation::updateLicenseState(licenseManagerPath_, true /*userSpace*/);
}

void DesktopActivation::onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus)
{

}

void DesktopActivation::onUpdateLicenseState()
{
   updateLicenseState();
}

} // namespace activation
} // namespace desktop
} // namespace rstudio
