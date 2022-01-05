/*
 * DesktopLicenseEnginePro.cpp
 *
 * Copyright (C) 2022 by RStudio, PBC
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

#include "DesktopLicenseEnginePro.hpp"

#include <QApplication>

#include <core/system/Environment.hpp>
#include <core/activation/Activation.hpp>
#include <core/StringUtils.hpp>

#include <boost/algorithm/string/trim.hpp>

#include "DesktopOptions.hpp"
#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
#include "pro/DesktopLicenseDialogPro.hpp"
#include "pro/DesktopUtilsPro.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

bool parseLicenseFileFields(const json::Object& json, std::string* pFile, std::string* pLicensee)
{
   (void)json::readObject(json, "license-file", *pFile);
   boost::algorithm::trim(*pFile);
   if (pFile->empty())
      return false;

   (void)json::readObject(json, "licensee", *pLicensee);
   boost::algorithm::trim(*pLicensee);
   return true;
}

} // anonymous namespace

LicenseEngine::LicenseEngine()
{
   pLicenseInvoker_ = std::make_shared<LicenseCommand>();
}

bool LicenseEngine::locateLicenseManager(
      const QStringList& /* arguments */,
      const core::FilePath& installPath,
      bool devMode)
{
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

void LicenseEngine::detectLicense()
{
   pLicenseInvoker_->abort();
   pLicense_.reset(nullptr);
   licenseKey_.clear();
   licenseFile_.clear();
   licensee_.clear();
   hasNoTrial_ = false;
   daysLeft_ = 0;
   trialType_ = TrialType::NONE;

   QString title = desktop::activation().editionName();
   QStringList args;
   QString msg = tr("Detecting RStudio license system.");
   Error error = pLicenseInvoker_->runLicenseJSONCommand(
         getMainWindow(), QStringLiteral("get-verify"), args, title, msg,
         [this, title, msg](const json::Object& json, core::activation::LicError code) {
            switch(code)
            {
            case core::activation::LicError::OK:
               {
                  bool initialized = false;
                  core::Error error = core::json::readObject(json, "initialized", initialized);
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

                  std::string licenseScope;
                  error = json::readObject(json, "license-scope", licenseScope);
                  if (error)
                  {
                     emitLaunchError(tr("Unable to determine initial licensing mode"));
                     return;
                  }
                  bool userspace = (licenseScope == "user");

                  // All good, carry on to next stage of startup
                  licenseManager_.userspace_ = userspace;
                  checkForLicenseKey();
               }
               break;

            default:
               LicenseCommand::showDetailedErrorMsgBox(getMainWindow(), json, title, msg);
               emitLaunchError();
               break;
            }

         },
         [this]() { // onError
            emitLaunchError(tr("Failure to detect license system."));
         },
         [this]() { // onCancel
            emitLaunchError();
         });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to detect license system."));
   }
}

void LicenseEngine::initializeLicenseSystem()
{
   // "license-manager initialize --userspace"
   QString title = desktop::activation().editionName();{}
   QString msg = tr("Initializing RStudio license system.");
   QStringList args;
   args.push_back(QStringLiteral("--userspace"));
   Error error = pLicenseInvoker_->runLicenseJSONCommand(
         getMainWindow(), QStringLiteral("initialize"), args, title, msg,
            [this, title, msg](const json::Object& json, core::activation::LicError code) {
            switch(code)
            {
            case core::activation::LicError::OK:
            case core::activation::LicError::TRIAL_EXPIRED:
            case core::activation::LicError::VM:
               licenseManager_.userspace_ = true;

               if (code == core::activation::LicError::VM)
               {
                  preventAppQuitOnLastWindowClosed();
                  showWarning(
                        getMainWindow(),
                        title,
                        tr("%1 is running inside a virtual machine. Evaluation "
                           "inside a virtual machine requires either internet access or "
                           "an offline evaluation key.").arg(desktop::activation().editionName()),
                        tr("If this VM can be connected to the internet, please do so and then Quit "
                           "and restart %1. Otherwise, click the \"Begin Evaluation\" button "
                           "in the Manage RStudio License dialog to request an offline "
                           "evaluation key.").arg(desktop::activation().editionName()));
               }
               checkForLicenseKey();
               break;

            default:
               LicenseCommand::showDetailedErrorMsgBox(getMainWindow(), json, title, msg);
               emitLaunchError();
               break;
            }
         },
         [this]() { // onError
            emitLaunchError(tr("Failure to initialize license system."));
         },
         [this]() { // onCancel
            emitLaunchError();
         });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to initialize license system."));
   }
}

void LicenseEngine::checkForLicenseKey()
{
   QString title = desktop::activation().editionName();
   QStringList args;
   QString msg = tr("Checking for license key.");
   Error error = pLicenseInvoker_->runLicenseJSONCommand(
         getMainWindow(),
         QStringLiteral("status-offline"), args, title, msg,
         [this, title, msg](const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               {
                  // may be absent, ignore errors
                  (void)json::readObject(json, "days-left", daysLeft_);

                  // license-manager doesn't always emit has-trial=true, but if it emits
                  // has-trial=false we want to know
                  bool hasTrial = false;
                  Error error = json::readObject(json, "has-trial", hasTrial);
                  if (error)
                  {
                     // ignore lack of "has-trial"
                  }
                  else
                  {
                     hasNoTrial_ = !hasTrial;
                  }

                  if (!hasNoTrial_)
                  {
                     // determine trial type, as this determines techniques available to
                     // extend the trial; "trial-type" may be absent
                     std::string trialType;
                     (void)json::readObject(json, "trial-type", trialType);
                     trialType = string_utils::toLower(trialType);
                     if (trialType == "unverified")
                        trialType_ = TrialType::UNVERIFIED;
                     else if (trialType == "verified")
                        trialType_ = TrialType::VERIFIED;
                     else if (trialType == "file")
                        trialType_ = TrialType::FILE;
                  }

                  // license-file mode checks
                  std::string licenseFile;
                  std::string licensee;
                  if (parseLicenseFileFields(json, &licenseFile, &licensee))
                  {
                     if (licensee.empty())
                     {
                        // hmm, having a license-file without a licensee is suspicious;
                        // let's skip on to look for a different license type
                        determineTrialType();
                        return;
                     }
                     licenseFile_ = QString::fromStdString(licenseFile);
                     licensee_ = QString::fromStdString(licensee);
                  }

                  // product-key won't be there if there isn't a key, so ignore error return
                  std::string key;
                  (void)json::readObject(json, "product-key", key);
                  boost::algorithm::trim(key);
                  if (!key.empty())
                  {
                     if (licenseFile_.isEmpty())
                        licenseManager_.mode = core::activation::LICENSE_LOCAL;
                     else
                        licenseManager_.mode = core::activation::LICENSE_LOCAL_FILE;
                     licenseKey_ = QString::fromStdString(key);
                     checkLicenseStatus();
                     return;
                  }
                  determineTrialType();
               }
               break;

            default:
               LicenseCommand::showDetailedErrorMsgBox(getMainWindow(), json, title, msg);
               emitLaunchError();
               break;
            }
         },
         [this]() { // onError
            emitLaunchError(tr("Error while checking if there is a license key"));
         },
         [this]() { // onCancel
            emitLaunchError();
         });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to check if there is a license key."));
   }
}

void LicenseEngine::determineTrialType()
{
   // Different UI handling if trial is based on a license file versus LimeLM
   licenseManager_.mode = (getTrialType() == TrialType::FILE) ?
            core::activation::LICENSE_LOCAL_FILE : core::activation::LICENSE_TRIAL;
   checkLicenseStatus();
}

void LicenseEngine::checkLicenseStatus()
{
   switch (licenseManager_.mode)
   {
   case core::activation::LICENSE_TRIAL:
   case core::activation::LICENSE_LOCAL:
   case core::activation::LICENSE_LOCAL_FILE:
      pLicense_.reset(new LocalLicense());
      break;

   case core::activation::LICENSE_UNKNOWN:
   default:
      emitLaunchError(tr("Unsupported license type."));
      return;
   }

   if (licenseManager_.mode == core::activation::LICENSE_LOCAL)
   {
      core::activation::setLicenseExpired();

      std::string message("This version of RStudio Desktop Professional requires activation with a license file.");
      message += "\n\nPlease contact RStudio Support to obtain a license file.";
      std::string licenseMessage = activation().currentLicenseStateMessage();
      showMessageBox(QMessageBox::Critical,
                     pMainWindow_,
                     desktop::activation().editionName(),
                     QString::fromUtf8("Legacy license key detected."),
                     QString::fromUtf8(message.c_str()));
      activation().showLicenseDialog(true/*showQuitButton*/);
   }
   else
   {
      // obtain initial license; if successful will trigger first session, if needed; otherwise
      // shows the license dialog (or exits if there's a critical error)
      pLicense_->acquireLicense();
   }
}

void LicenseEngine::emitLaunchError(QString message)
{
   desktop::activation().emitLaunchError(message);
}

void LicenseEngine::emitLaunchError()
{
   desktop::activation().emitLaunchError();
}

bool LicenseEngine::allowProductUsage(core::activation::LicError* pLicError)
{
   return core::activation::allowProductUsage(kGracePeriodDays, pLicError);
}

std::string LicenseEngine::currentLicenseStateMessage(bool includeNonAlert)
{
   return core::activation::currentLicenseStateMessage(kGracePeriodDays, kWarningWindowDays, includeNonAlert);
}

std::string LicenseEngine::licenseStatus()
{
   switch (licenseManager_.mode)
   {
   case core::activation::LICENSE_LOCAL_FILE:
      {
      QString msg = tr("Licensee: %1\n%2")
            .arg(getLicensee())
            .arg(QString::fromStdString(core::activation::currentLicenseStateMessage(
                    kGracePeriodDays, kWarningWindowDays, true /*includeNonAlert*/)));
      return msg.toStdString();
      }

   case core::activation::LICENSE_REMOTE:
   case core::activation::LICENSE_REMOTE_ENV:
   case core::activation::LICENSE_REMOTE_AUTO:
      return std::string("Error: Floating License Server no longer supported.");

   default:
      break;
   }
   return core::activation::currentLicenseStateMessage(
         kGracePeriodDays, kWarningWindowDays, true /*includeNonAlert*/);
 }

core::FilePath LicenseEngine::licenseManagerPath() const
{
   return licenseManager_.licenseManagerPath;
}

void LicenseEngine::setMainWindow(QWidget* pMainWindow)
{
   pMainWindow_ = pMainWindow;
}

core::activation::LicenseMode LicenseEngine::getLicenseMode() const
{
   return licenseManager_.mode;
}

QString LicenseEngine::getLicensee() const
{
   return licensee_;
}

QString LicenseEngine::getLicenseFile() const
{
   return licenseFile_;
}

QString LicenseEngine::getLicenseKey() const
{
   return licenseKey_;
}

QWidget* LicenseEngine::getMainWindow()
{
   return pMainWindow_;
}

void LicenseEngine::showLicenseDialog(bool showQuitButton)
{
   bool quitApplication = false;
   if (licenseManager_.userspace_)
   {
      LicenseDialog dialog(pMainWindow_, showQuitButton);
      int dialogResult = dialog.exec();
      quitApplication = showQuitButton && dialogResult == QDialog::Rejected;
   }
   else
   {
     showWarning(pMainWindow_,
                 desktop::activation().editionName(),
                 tr("The RStudio license settings cannot be modified by this user."),
                 tr("Contact system administrator for assistance."));
   }

   if (quitApplication)
   {
      // we quit here to ensure the LicenseDialog has already been destructed
      emitLaunchError();
   }
}

const core::activation::LicenseManager& LicenseEngine::getLicenseManager()
{
   return licenseManager_;
}

TrialType LicenseEngine::getTrialType() const
{
   return trialType_;
}

void LicenseEngine::releaseLicense()
{
   pLicense_.reset();
}

Error LicenseEngine::installLicenseFile(
      QWidget* pParentWidget,
      const core::FilePath& licenseFilePath,
      std::function<void()> onInstalled,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Activating license file");

   QStringList args;
   args.push_back(QString::fromStdString(licenseFilePath.getAbsolutePath()));

   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("activate-file"), args, title, msg, 0/*showDialogDelayMs*/,
         [pParentWidget, onInstalled, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               onInstalled();
               break;
            case core::activation::LicError::NOT_LICENSE:
               showError(pParentWidget, title,
                         tr("File selected is not a valid RStudio license file."), QString());
               break;
            default:
               LicenseCommand::showDetailedErrorMsgBox(pParentWidget, json, title, msg);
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

Error LicenseEngine::removeLicenseFile(
         QWidget* pParentWidget,
         std::function<void()> onRemoved,
         std::function<void()> onError,
         std::function<void()> /*onCancel*/)
{
   QString title = tr("Remove License");
   core::FilePath file(licenseFile_.toStdString());
   if (!file.exists())
   {
      showError(pParentWidget, title,
                tr("License file not found."), licenseFile_);
      onError();
      return Success();
   }

   Error error = file.remove();
   if (error)
   {
      showError(pParentWidget, title,
                tr("Unable to delete license file."),
                licenseFile_);
      onError();
      return error;
   }
   onRemoved();
   return Success();
}

} // namespace desktop
} // namespace rstudio
