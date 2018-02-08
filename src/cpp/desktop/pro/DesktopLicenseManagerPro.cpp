/*
 * DesktopLicenseManagerPro.cpp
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

#include "DesktopLicenseManagerPro.hpp"

#include <core/system/Environment.hpp>
#include <core/activation/Activation.hpp>
#include <core/activation/LicenseError.hpp>

#include <boost/algorithm/string/trim.hpp>

#include "DesktopOptions.hpp"
#include "DesktopActivationOverlay.hpp"
#include "pro/DesktopLicenseDialogPro.hpp"
#include "pro/DesktopUtilsPro.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

} // anonymous namespace

DesktopLicenseManager::DesktopLicenseManager()
{
   pLicenseInvoker_ = std::make_shared<DesktopLicenseCommand>();
}

DesktopLicenseManager::~DesktopLicenseManager()
{
}

bool DesktopLicenseManager::locateLicenseManager(
      const QStringList& arguments,
      const core::FilePath& installPath,
      bool devMode)
{
   desktop::optionsPro().initFromCommandLine(arguments);

   // populate licenseManager values
   licenseManager_.mode = core::activation::LICENSE_UNKNOWN;
   licenseManager_.licenseManagerPath = findLicenseManagerPath(installPath, devMode);
   if (!licenseManager_.licenseManagerPath.exists())
   {
      emitLaunchError(tr("Required product component not found."));
      return false;
   }
   return true;
}

void DesktopLicenseManager::detectLicense()
{
   desktop::setProxy(&licenseManager_);

   QString title = tr("RStudio Pro");
   QStringList args;
   QString message = tr("Detecting RStudio license system.");
   Error error = pLicenseInvoker_->runLicenseCommand(
         pMainWindow_, QStringLiteral("get-verify"), args, title, message,
         [this](const std::string& result) {
            json::Object json;
            Error error = DesktopLicenseCommand::parseJsonResponse(result, &json);
            if (error)
            {
               emitLaunchError(tr("Unable to determine initial licensing mode"));
               return;
            }

            bool initialized = false;
            error = core::json::readObject(json, "initialized", &initialized);
            if (error)
            {
               emitLaunchError(tr("Unable to determine if licensing is configured."));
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
               emitLaunchError(tr("Unable to determine initial licensing mode"));
               return;
            }

            // All good, carry on to next stage of startup
            licenseManager_.userspace_ = userspace;
            checkForLicenseKey();
         },
         [this]() {
            // user hit cancel
            emitLaunchError();
         });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to detect license system."));
   }
}

void DesktopLicenseManager::initializeLicenseSystem()
{
   // "license-manager initialize --userspace"
   QString title = tr("RStudio Pro");
   QString msg = tr("Initializing RStudio license system.");
   QStringList args;
   args.push_back(QStringLiteral("--userspace"));
   Error error = pLicenseInvoker_->runLicenseCommand(
         nullptr,
         QStringLiteral("initialize"),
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
               emitLaunchError();
            }
         },
         [this]() {
            // user hit cancel
            emitLaunchError();
         });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to initialize license system."));
   }
}

void DesktopLicenseManager::checkForLicenseKey()
{
   // TODO (gary) also detect if we're using LICENSE_LOCAL_FILE
   QString title = tr("RStudio Pro");
   QStringList args;
   QString message = tr("Checking for license key.");
   Error error = pLicenseInvoker_->runLicenseCommand(
         nullptr,
         QStringLiteral("status-offline"), args, title, message,
         [this](const std::string& result) {
            json::Object json;
            Error error = DesktopLicenseCommand::parseJsonResponse(result, &json);
            if (error)
            {
               emitLaunchError(tr("Unable to check if there is a license key"));
               return;
            }

            // product-key won't be there if there isn't a key, so ignore error return
            std::string key;
            (void)json::readObject(json, "product-key", &key);
            boost::algorithm::trim(key);
            if (!key.empty())
            {
               licenseManager_.mode = core::activation::LICENSE_LOCAL;
               licenseKey_ = QString::fromStdString(key);
               checkLicenseStatus();
               return;
            }

            checkServerAdminConfig();
         },
         [this]() {
            // user hit cancel
            emitLaunchError();
         });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to check if there is a license key."));
   }
}

void DesktopLicenseManager::checkServerAdminConfig()
{
   // Get currently saved license-server, if any
   Error error = getSavedLicenseServer(pMainWindow_,
         [this](const std::string& savedServer) {

            std::string licenseServer = system::getenv("RSTUDIO_PRO_LICENSE_SERVER");
            boost::algorithm::trim(licenseServer);
            if (!licenseServer.empty())
            {
               QString errMsg = tr("Unable to save license server specified\nby RSTUDIO_PRO_LICENSE_SERVER environment variable.");

               // License-server set via environment variable overrides manual setting and prevents
               // auto-detect.
               licenseManager_.mode = core::activation::LICENSE_REMOTE_ENV;
               licenseManager_.licenseServer = licenseServer;
               if (licenseServer != savedServer)
               {
                  Error error = setLicenseServer(pMainWindow_, licenseServer,
                        []() { // onSet
                        },
                        [this, errMsg]() { // onError
                           emitLaunchError(errMsg);
                           return;
                        },
                        [this]() { // onCancel
                           emitLaunchError();
                           return;
                        });
                  if (error)
                  {
                     LOG_ERROR(error);
                     emitLaunchError(errMsg);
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
         emitLaunchError();
      });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to determine currently saved license server."));
   }
}

void DesktopLicenseManager::autodetectServer()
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

void DesktopLicenseManager::checkLicenseStatus()
{
   if (desktop::optionsPro().editLicense())
   {
      showLicenseDialog();
   }

   switch (licenseManager_.mode)
   {
   case core::activation::LICENSE_TRIAL:
   case core::activation::LICENSE_LOCAL:
   case core::activation::LICENSE_LOCAL_FILE:
      localLicense_.reset(new DesktopLocalLicense());
      localLicense_->acquireLicense(licenseManager_, pMainWindow_ == nullptr);
      break;

   case core::activation::LICENSE_REMOTE:
   case core::activation::LICENSE_REMOTE_ENV:
   case core::activation::LICENSE_REMOTE_AUTO:
      // acquire our initial lease on the floating license
      remoteLicense_.reset(new DesktopRemoteLicense());
      remoteLicense_->acquireLicense(licenseManager_, pMainWindow_ == nullptr);
      break;

   case core::activation::LICENSE_UNKNOWN:
   default:
      emitLaunchError(tr("Unsupported license type."));
      break;
   }
}

void DesktopLicenseManager::emitLaunchError(QString message)
{
   desktop::activation().emitLaunchError(message);

}

void DesktopLicenseManager::emitLaunchError()
{
   desktop::activation().emitLaunchError();
}

bool DesktopLicenseManager::allowProductUsage()
{
   return core::activation::allowProductUsage(kGracePeriodDays);
}

std::string DesktopLicenseManager::currentLicenseStateMessage()
{
   return core::activation::currentLicenseStateMessage(kGracePeriodDays, kWarningWindowDays);
}

std::string DesktopLicenseManager::licenseStatus()
{
   switch (licenseManager_.mode)
   {
   case core::activation::LICENSE_REMOTE:
   case core::activation::LICENSE_REMOTE_ENV:
   case core::activation::LICENSE_REMOTE_AUTO:
      return std::string("Floating License Server (") + licenseManager_.licenseServer + ")";
      break;

   default:
      break;
   }
   return core::activation::currentLicenseStateMessage(
         kGracePeriodDays, kWarningWindowDays, true /*includeNonAlert*/);
 }

core::FilePath DesktopLicenseManager::licenseManagerPath() const
{
   return licenseManager_.licenseManagerPath;
}

void DesktopLicenseManager::setMainWindow(QWidget* pMainWindow)
{
   pMainWindow_ = pMainWindow;
}

core::activation::LicenseMode DesktopLicenseManager::getLicenseMode() const
{
   return licenseManager_.mode;
}

QString DesktopLicenseManager::getLicenseServer() const
{
   return QString::fromStdString(licenseManager_.licenseServer);
}

QString DesktopLicenseManager::getLicenseKey() const
{
   return licenseKey_;
}

Error DesktopLicenseManager::getSavedLicenseServer(
      QWidget* pParentWidget,
      std::function<void(const std::string& server)> onGotServer,
      std::function<void()> onCancel)
{
   QStringList args;
   Error error = pLicenseInvoker_->runLicenseCommand(
         pParentWidget, QStringLiteral("status-remote"),
         args, tr("RStudio Pro"), tr("Loading current license-server setting."),
         [onGotServer](const std::string& result) {
            std::string server;
            json::Object json;
            Error error = DesktopLicenseCommand::parseJsonResponse(result, &json);
            if (error)
            {
               LOG_ERROR(error);
               onGotServer(server);
               return;
            }

            json::readObject(json, "license-server", &server);
            boost::algorithm::trim(server);
            if (server == "<unknown>")
            {
               server.clear();
            }
            onGotServer(server);
         },
         [onCancel]() {
            onCancel();
         });
   if (error)
   {
      return error;
   }
   return Success();
}

Error DesktopLicenseManager::setLicenseServer(
      QWidget* pParentWidget,
      const std::string& licenseServer,
      std::function<void()> onSet,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = tr("RStudio Pro");
   QString msg = tr("Saving license server setting.");

   QStringList args;
   args.push_back(QString::fromStdString(licenseServer));
   Error error = pLicenseInvoker_->runLicenseCommand(
         pParentWidget, QStringLiteral("license-server"),
         args, title, msg,
         [onSet, onError, title, msg, pParentWidget](const std::string& result) {
            if (DesktopLicenseCommand::commandSucceeded(pParentWidget, result, title, msg))
            {
               onSet();
            }
            else
            {
               onError();
            }
         },
         [onCancel]() {
            onCancel();
         });
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }
   return Success();
}

Error DesktopLicenseManager::activateLicenseKey(
      QWidget* pParentWidget,
      const std::string& licenseKey,
      std::function<void()> onSet,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = tr("RStudio Pro");
   QString msg = tr("Activating license key");

   QStringList args;
   args.push_back(QString::fromStdString(licenseKey));

   return pLicenseInvoker_->runLicenseCommand(
         pParentWidget, QStringLiteral("activate"),
         args, title, msg, false,
         [this, pParentWidget, onSet, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code, const QString& errorMsg) {

            switch (code)
            {
            case core::activation::LicError::OK:
               {
                  // check if the key that was activated has expired
                  std::string status;
                  Error error = core::json::readObject(json, "status", &status);
                  if (error)
                  {
                     emitLaunchError(tr("Unable to determine license key expiration status"));
                     return;
                  }
                  if (status == "expired")
                  {
                     emitLaunchError(tr("License key has expired"));
                     return;
                  }
                  else if (status == "evaluation")
                  {
                     emitLaunchError(tr("Tried to activate with evaluation key"));
                     return;
                  }
                  else if (status == "activated")
                  {
                     onSet();
                     return;
                  }
                  else
                  {
                     emitLaunchError(tr("Unknown activation status"));
                     return;
                  }
               }
               break;
            case core::activation::LicError::INET:
               DesktopLicenseCommand::showErrorResponseMsgBox(
                        pParentWidget, title,
                        tr("Connection to Server Failed"),
                        tr("Ensure that you have a working Internet connection and that you've "
                           "configured any required proxies.\n\nIf this computer cannot be "
                           "connected to the Internet, please use the \"Offline Activation\" "
                           "button, instead."));
               onError();
               break;
            case core::activation::LicError::FAIL:
               DesktopLicenseCommand::showErrorResponseMsgBox(
                        pParentWidget, title,
                        tr("Activation failed"),
                        tr("Please check that you have entered the product key correctly and try again."));
               onError();
               break;

            default:
               DesktopLicenseCommand::showDetailedErrorMsgBox(pParentWidget, json, title, msg);
               onError();
               break;
            }
         },
         [onError]() {
            onError();
         },
         [onCancel]() {
            onCancel();
         });
}

Error DesktopLicenseManager::deactivateLicenseKey(
      QWidget* pParentWidget,
      std::function<void()> onDeactivated,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = tr("RStudio Pro");
   QString msg = tr("Deactivating license key");

   QStringList args;

   return pLicenseInvoker_->runLicenseCommand(
         pParentWidget, QStringLiteral("deactivate"),
         args, title, msg, true,
         [this, pParentWidget, onDeactivated, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code, const QString& errorMsg) {
            switch (code)
            {
            case core::activation::LicError::OK:
               onDeactivated();
               break;
            default:
               onError();
               break;
            }
         },
         [onError]() {
            onError();
         },
         [onCancel]() {
            onCancel();
         });
}

Error DesktopLicenseManager::clearLicenseServer(
      QWidget* pParentWidget,
      std::function<void()> onServerCleared,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = tr("RStudio Pro");
   QString msg = tr("Clearing license server");

   QStringList args;

   return pLicenseInvoker_->runLicenseCommand(
         pParentWidget, QStringLiteral("clear-license-server"),
         args, title, msg, true,
         [this, pParentWidget, onServerCleared, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code, const QString& errorMsg) {
            switch (code)
            {
            case core::activation::LicError::OK:
               onServerCleared();
               break;
            default:
               onError();
               break;
            }
         },
         [onError]() {
            onError();
         },
         [onCancel]() {
            onCancel();
         });
}

void DesktopLicenseManager::showLicenseDialog()
{
   DesktopLicenseDialogPro dialog(pMainWindow_);
   dialog.exec();
}

} // namespace desktop
} // namespace rstudio
