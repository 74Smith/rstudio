/*
 * DesktopActivationOverlay.cpp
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

#include "DesktopActivationOverlay.hpp"

#include <QApplication>
#include <QPushButton>

#include <core/activation/Activation.hpp>
#include <core/Error.hpp>
#include <core/FilePath.hpp>

#include "DesktopUtils.hpp"
#include "DesktopOptions.hpp"

#include "pro/DesktopUtilsPro.hpp"
#include "pro/DesktopLicenseDialogPro.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

} // anonymous namespace

DesktopActivation& activation()
{
   static DesktopActivation singleton;
   return singleton;
}

DesktopActivation::DesktopActivation() = default;

bool DesktopActivation::allowProductUsage()
{
   return core::activation::allowProductUsage(kGracePeriodDays);
}

std::string DesktopActivation::currentLicenseStateMessage()
{
   return core::activation::currentLicenseStateMessage(kGracePeriodDays, kWarningWindowDays);
}

std::string DesktopActivation::licenseStatus()
{
   return core::activation::licenseStatus(licenseManager_);
}

void DesktopActivation::getInitialLicense(const QStringList& arguments,
                                          const core::FilePath& installPath,
                                          bool devMode)
{
   detectLicenseSystem(arguments, installPath, devMode, [this]() {
      configureLicense();
   });
}

void DesktopActivation::showLicenseDialog(QWidget* pParent)
{
   if (!desktop::options().runDiagnostics())
      desktop::showLicenseDialog(pParent);
}

void DesktopActivation::emitLicenseLostSignal()
{
   emit licenseLost(QString::fromUtf8(currentLicenseStateMessage().c_str()));
}

void DesktopActivation::emitLaunchFirstSession()
{
   emit launchFirstSession();
}

void DesktopActivation::emitLaunchError(QString message, bool showMessage)
{
   core::activation::setLicenseExpired();
   emit launchError(message, showMessage);
}

// Private implementation below here to simplify merging with Open Source
/////////////////////////////////////////////////////////////////////////

void DesktopActivation::detectLicenseSystem(const QStringList& arguments,
                                            const core::FilePath& installPath,
                                            bool devMode,
                                            std::function<void()> afterDetected)
{
   // Determine if licensing is initialized. If not, then go initialize it. Otherwise,
   // detect if we're in userspace or elevated licensing mode and proceed with startup.
   
   desktop::optionsPro().initFromCommandLine(arguments);

   licenseManager_.licenseManagerPath = findLicenseManagerPath(installPath, devMode);
   if (!licenseManager_.licenseManagerPath.exists())
   {
      emitLaunchError(tr("Required product component not found."), true);
      return;
   }
   
   QString title = tr("RStudio Pro");
   desktop::setProxyFromEnvironment(&licenseManager_);

   QStringList args;
   QString message = tr("Detecting RStudio license system.");
   Error error = licenseInvoker_.runCommand(
         nullptr, QString::fromUtf8("get-verify"), args, title, message,
         [this, afterDetected](const std::string& result) {
            json::Object json;
            Error error = DesktopLicenseCommand::parseJsonResponse(result, &json);
            if (error)
            {
               emitLaunchError(tr("Unable to determine initial licensing mode"), true);
               return;
            }
      
            bool initialized = false;
            error = json::readObject(json, "initialized", &initialized);
            if (error)
            {
               emitLaunchError(tr("Unable to determine if licensing is configured."), true);
               return;
            }

            if (!initialized)
            {
               initializeLicenseSystem(afterDetected);
               return;
            }
            
            bool userspace;
            error = json::readObject(json, "userspace", &userspace);
            if (error)
            {
               emitLaunchError(tr("Unable to determine initial licensing mode"), true);
               return;
            }
            
            // All good, carry on to next stage of startup
            licenseManager_.userspace_ = userspace;
            afterDetected();
         },
         [this]() {
            // user hit cancel
            emitLaunchError(QString(), false);
         });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to detect license system."), true);
   }
}
   
void DesktopActivation::initializeLicenseSystem(std::function<void()> afterInitialized)
{
   // "license-manager initialize --userspace"
   QString title = tr("RStudio Pro");
   QString msg = tr("Initializing RStudio license system.");
   QStringList args;
   args.push_back(QString::fromUtf8("--userspace"));
   Error error = licenseInvoker_.runCommand(
         nullptr,
         QString::fromUtf8("initialize"), 
         args, title, msg,
         [this, title, msg, afterInitialized](const std::string& result) {
            if (DesktopLicenseCommand::commandSucceeded(nullptr, result, title, msg))
            {
               licenseManager_.userspace_ = true;
               afterInitialized();
            }
            else
            {
               // already displayed an error message to user
               emitLaunchError(QString(), false);
            }
         },
         [this]() {
            // user hit cancel
            emitLaunchError(QString(), false);
         });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to initialize license system."), true);
   }
}

void DesktopActivation::configureLicense()
{
   if (desktop::optionsPro().editLicense())
   {
      if (!desktop::options().runDiagnostics())
         desktop::showLicenseDialog(nullptr/*pParent*/);
   }

   setLicenseManagerFromEnvironment(&licenseManager_);
   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN ||
      (licenseManager_.mode == core::activation::LICENSE_REMOTE &&
         licenseManager_.licenseServer.empty()))
   {
      // TODO (gary) attempt licensing server autodiscover
      // probably want some modal progress UI with cancel option
      // if successful save in licenseManager_.licenseServer, set licenseManager_.mode
      // to LICENSE_REMOTE, and update user licensemode preference
   }

   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN ||
         licenseManager_.mode == core::activation::LICENSE_LOCAL)
   {
      // Default to local license mode if not previously configured or discovery failed
      licenseManager_.mode = core::activation::LICENSE_LOCAL;
      desktop::optionsPro().setLicenseMode(licenseManager_.mode);

      localLicense_.reset(new DesktopLocalLicense());
      localLicense_->acquireLicense(licenseManager_);
   }
   else if (licenseManager_.mode == core::activation::LICENSE_REMOTE)
   {
      // acquire our initial lease on the floating license
      remoteLicense_.reset(new DesktopRemoteLicense());
      remoteLicense_->acquireLicense(licenseManager_);
   }
   else
   {
      emitLaunchError(tr("Unsupported license type."), true);
      return;
   }
}

void DesktopActivation::showNoLicenseDialog(QWidget* pParent)
{
   // Make sure we've entered the main event loop before showing this dialog. Impacts how we
   // exit the program if that's what user selects, and don't want to stipulate that this
   // dialog can only be used before or during main loop.
   QTimer::singleShot(0, [this, pParent]() {

      QMessageBox msgBox(pParent);
      msgBox.setWindowTitle(tr("RStudio Pro"));
      msgBox.setIcon(safeMessageBoxIcon(QMessageBox::Critical));
      msgBox.setText(QString::fromStdString(desktop::activation().licenseStatus()));
      msgBox.setInformativeText(tr("Click <b>Manage License</b> if you are ready to enter RStudio Pro licensing information now."));
      QPushButton *manageButton = msgBox.addButton(tr("Manage License"), QMessageBox::ActionRole);
      msgBox.addButton(QMessageBox::Close);
      msgBox.setDefaultButton(QMessageBox::Close);
      msgBox.exec();
      
      if (msgBox.clickedButton() == manageButton)
      {
         showLicenseDialog(pParent);
         
         // TODO (gary) remove this once the license-management dialog is implemented; it will
         // will take care of invoking the next action, but for now always exit
         qApp->exit(EXIT_FAILURE);
      }
      else
      {
         qApp->exit(EXIT_FAILURE);
      }
   });
}

const core::activation::LicenseManager& DesktopActivation::getLicenseManager() const
{
   return licenseManager_;
}

} // namespace desktop
} // namespace rstudio
