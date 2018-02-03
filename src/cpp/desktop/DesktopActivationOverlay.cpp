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

#include <boost/algorithm/string/trim.hpp>

#include <core/activation/Activation.hpp>
#include <core/Error.hpp>
#include <core/FilePath.hpp>
#include <core/system/Environment.hpp>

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

DesktopActivation::DesktopActivation()
{
   pLicenseInvoker_ = std::make_shared<DesktopLicenseCommand>();
}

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
   detectLicenseSystem(arguments, installPath, devMode);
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
                                            bool devMode)
{
   desktop::optionsPro().initFromCommandLine(arguments);

   // populate licenseManager values
   licenseManager_.mode = core::activation::LICENSE_UNKNOWN;
   licenseManager_.licenseManagerPath = findLicenseManagerPath(installPath, devMode);
   if (!licenseManager_.licenseManagerPath.exists())
   {
      emitLaunchError(tr("Required product component not found."), true);
      return;
   }
   desktop::setProxy(&licenseManager_);

   QString title = tr("RStudio Pro");
   QStringList args;
   QString message = tr("Detecting RStudio license system.");
   Error error = pLicenseInvoker_->runCommand(
         nullptr, QString::fromUtf8("get-verify"), args, title, message,
         [this](const std::string& result) {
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
               initializeLicenseSystem();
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
            checkForLicenseKey();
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
   
void DesktopActivation::initializeLicenseSystem()
{
   // "license-manager initialize --userspace"
   QString title = tr("RStudio Pro");
   QString msg = tr("Initializing RStudio license system.");
   QStringList args;
   args.push_back(QString::fromUtf8("--userspace"));
   Error error = pLicenseInvoker_->runCommand(
         nullptr,
         QString::fromUtf8("initialize"), 
         args, title, msg,
         [this, title, msg](const std::string& result) {
            if (DesktopLicenseCommand::commandSucceeded(nullptr, result, title, msg))
            {
               licenseManager_.userspace_ = true;
               checkForLicenseKey();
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

void DesktopActivation::checkForLicenseKey()
{
   QString title = tr("RStudio Pro");
   QStringList args;
   QString message = tr("Checking for license key.");
   Error error = pLicenseInvoker_->runCommand(
         nullptr, QString::fromUtf8("status-offline"), args, title, message,
         [this](const std::string& result) {
            json::Object json;
            Error error = DesktopLicenseCommand::parseJsonResponse(result, &json);
            if (error)
            {
               emitLaunchError(tr("Unable to check if there is a license key"), true);
               return;
            }

            // product-key won't be there if there isn't a key, so ignore error return
            std::string key;
            (void)json::readObject(json, "product-key", &key);
            boost::algorithm::trim(key);
            if (!key.empty())
            {
               licenseManager_.mode = core::activation::LICENSE_LOCAL;
               checkLicenseStatus();
               return;
            }
            
            checkServerAdminConfig();
         },
         [this]() {
            // user hit cancel
            emitLaunchError(QString(), false);
         });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to check if there is a license key."), true);
   }
}

void DesktopActivation::checkServerAdminConfig()
{
   // Get currently saved license-server, if any
   Error error = getSavedLicenseServer(tr("RStudio Pro"), tr("Loading current license-server setting."),
         [this](const std::string& savedServer) {

            std::string licenseServer = system::getenv("RSTUDIO_PRO_LICENSE_SERVER");
            boost::algorithm::trim(licenseServer);
            if (!licenseServer.empty())
            {
               // License-server set via environment variable overrides manual setting and prevents
               // auto-detect.
               licenseManager_.mode = core::activation::LICENSE_REMOTE_ENV;
               licenseManager_.licenseServer = licenseServer;
               if (licenseServer != savedServer)
               {
                  Error error = rstudio::core::activation::setLicenseServer(licenseManager_);
                  if (error)
                  {
                     LOG_ERROR(error);
                     emitLaunchError(tr("Unable to save license server specified\nby RSTUDIO_PRO_LICENSE_SERVER environment variable."), true);
                     return;
                  }
               }
               checkLicenseStatus();
            }
            else
            {
               licenseManager_.licenseServer = savedServer;
               autodetectServer();
            }
         },
      [this]() {
         // user hit cancel
         emitLaunchError(QString(), false);
      });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to determine currently saved license server."), true);
   }
}

void DesktopActivation::autodetectServer()
{
   // TODO (gary)
   // - see if autodetect is disabled via environment variable and/or a setting
   // - if we have no server or the auto-detected one has expired, perform auto-detect
   // - if auto-detect successful (or using previously cached server, set type to
   //   LICENSE_REMOTE_AUTO and persist it
   if (licenseManager_.licenseServer.empty())
   {
      licenseManager_.mode = core::activation::LICENSE_TRIAL;
   }
   else
   {
      licenseManager_.mode = core::activation::LICENSE_REMOTE;
   }
   checkLicenseStatus();
}

void DesktopActivation::checkLicenseStatus()
{
   if (desktop::optionsPro().editLicense())
   {
      if (!desktop::options().runDiagnostics())
         desktop::showLicenseDialog(nullptr/*pParent*/);
   }
   
   switch (licenseManager_.mode)
   {
   case core::activation::LICENSE_TRIAL:
   case core::activation::LICENSE_LOCAL:
      localLicense_.reset(new DesktopLocalLicense());
      localLicense_->acquireLicense(licenseManager_);
      break;

   case core::activation::LICENSE_REMOTE:
   case core::activation::LICENSE_REMOTE_ENV:
   case core::activation::LICENSE_REMOTE_AUTO:
      // acquire our initial lease on the floating license
      remoteLicense_.reset(new DesktopRemoteLicense());
      remoteLicense_->acquireLicense(licenseManager_);
      break;

   case core::activation::LICENSE_UNKNOWN:
   default:
      emitLaunchError(tr("Unsupported license type."), true);
      break;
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

std::shared_ptr<DesktopLicenseCommand> DesktopActivation::getLicenseInvoker()
{
   return pLicenseInvoker_;
}

} // namespace desktop
} // namespace rstudio
