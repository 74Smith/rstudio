/*
 * DesktopLicenseEnginePro.cpp
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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
   (void)json::readObject(json, "license-file", pFile);
   boost::algorithm::trim(*pFile);
   if (pFile->empty())
      return false;

   (void)json::readObject(json, "licensee", pLicensee);
   boost::algorithm::trim(*pLicensee);
   return true;
}

} // anonymous namespace

LicenseEngine::LicenseEngine()
{
   pLicenseInvoker_ = std::make_shared<LicenseCommand>();
}

bool LicenseEngine::locateLicenseManager(
      const QStringList& arguments,
      const core::FilePath& installPath,
      bool devMode)
{
   ProgramStatus status = desktop::optionsPro().read(arguments);
   if (status.exit())
   {
      if (status.exitCode() == EXIT_FAILURE)
      {
         emitLaunchError(tr("Error reading command-line arguments: %1 exiting")
                             .arg(activation().editionName()));
      }
      else
      {
         // silent exit, e.g. after --help
         emitLaunchError();
      }
      return false;
   }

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
   desktop::configureProxy(&licenseManager_, &proxySetByAdmin_);
   licenseKey_.clear();
   licenseFile_.clear();
   licensee_.clear();
   hasNoTrial_ = false;
   proxySetByAdmin_ = false;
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
                  core::Error error = core::json::readObject(json, "initialized", &initialized);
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
                  error = json::readObject(json, "license-scope", &licenseScope);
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
                  (void)json::readObject(json, "days-left", &daysLeft_);

                  // license-manager doesn't always emit has-trial=true, but if it emits
                  // has-trial=false we want to know
                  bool hasTrial = false;
                  Error error = json::readObject(json, "has-trial", &hasTrial);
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
                     (void)json::readObject(json, "trial-type", &trialType);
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
                        checkServerAdminConfig();
                        return;
                     }
                     licenseFile_ = QString::fromStdString(licenseFile);
                     licensee_ = QString::fromStdString(licensee);
                  }

                  // product-key won't be there if there isn't a key, so ignore error return
                  std::string key;
                  (void)json::readObject(json, "product-key", &key);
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
                  checkServerAdminConfig();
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

void LicenseEngine::checkServerAdminConfig()
{
   // Get currently saved license-server, if any
   Error error = getSavedLicenseServer(getMainWindow(),
         [this](const std::string& savedServer) {

            boost::optional<std::string> optLicenseServer = desktop::optionsPro().getLicenseServer();
            if (optLicenseServer && licenseManager_.userspace_)
            {
               std::string licenseServer = *optLicenseServer;
               QString errMsg = tr("Unable to save license server set by administrator.");

               // License-server set via conf file or command-line overrides manual setting
               // and prevents auto-detect.
               licenseManager_.mode = core::activation::LICENSE_REMOTE_ENV;
               licenseManager_.licenseServer = licenseServer;
               if (licenseServer != savedServer)
               {
                  Error error = setLicenseServer(getMainWindow(), licenseServer,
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
      [this]() { // onError
         emitLaunchError(tr("Error while checking if there is a saved license server"));
      },
      [this]() { // onCancel
         emitLaunchError();
      });
   if (error)
   {
      LOG_ERROR(error);
      emitLaunchError(tr("Unable to determine currently saved license server."));
   }
}

void LicenseEngine::autodetectServer()
{
   if (licenseManager_.licenseServer.empty())
   {
      if (desktop::optionsPro().getAutodetectLicenseServer())
      {
         // TODO (gary) -- perform autodetect of floating license server
         // TODO (gary) -- if autodetect successful, persist and set type to LICENSE_REMOTE_AUTO
         // TODO (gary) -- do autodetect if previously auto-detected server has expired
      }

      // Different UI handling if trial is based on a license file versus LimeLM
      licenseManager_.mode = (getTrialType() == TrialType::FILE) ?
               core::activation::LICENSE_LOCAL_FILE : core::activation::LICENSE_TRIAL;
   }
   else
   {
      licenseManager_.mode = core::activation::LICENSE_REMOTE;
   }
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

   case core::activation::LICENSE_REMOTE:
   case core::activation::LICENSE_REMOTE_ENV:
   case core::activation::LICENSE_REMOTE_AUTO:
      pLicense_.reset(new RemoteLicense());
      break;

   case core::activation::LICENSE_UNKNOWN:
   default:
      emitLaunchError(tr("Unsupported license type."));
      return;
   }

   // obtain initial license; if successful will trigger first session, if needed; otherwise
   // shows the license dialog (or exits if there's a critical error)
   pLicense_->acquireLicense();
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
   case core::activation::LICENSE_REMOTE:
   case core::activation::LICENSE_REMOTE_ENV:
   case core::activation::LICENSE_REMOTE_AUTO:
      return std::string("Floating License Server (") + licenseManager_.licenseServer + ")";

   case core::activation::LICENSE_LOCAL_FILE:
      {
      QString msg = tr("Licensee: %1\n%2")
            .arg(getLicensee())
            .arg(QString::fromStdString(core::activation::currentLicenseStateMessage(
                    kGracePeriodDays, kWarningWindowDays, true /*includeNonAlert*/)));
      return msg.toStdString();
      }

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

QString LicenseEngine::getLicenseServer() const
{
   return QString::fromStdString(licenseManager_.licenseServer);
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

Error LicenseEngine::getSavedLicenseServer(
      QWidget* pParentWidget,
      std::function<void(const std::string& server)> onGotServer,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QStringList args;
   QString msg = tr("Loading current license-server setting.");
   Error error = pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("status-remote"), args, title, msg,
         [this, title, msg, onGotServer, onError, onCancel](
                     const json::Object& json, core::activation::LicError code) {
            std::string server;
            switch (code)
            {
            case core::activation::LicError::OK:
               {
                  json::readObject(json, "license-server", &server);
                  boost::algorithm::trim(server);
                  if (server == "<unknown>")
                  {
                     server.clear();
                  }
                  onGotServer(server);
               }
               break;

            default:
               LicenseCommand::showDetailedErrorMsgBox(getMainWindow(), json, title, msg);
               onGotServer(server);
               break;
            }
         },
         [onError]() { // onError
            onError();
         },
         [onCancel]() { // onCancel
            onCancel();
         });
   if (error)
   {
      LOG_ERROR(error);
      return error;
   }
   return Success();
}

Error LicenseEngine::setLicenseServer(
      QWidget* pParentWidget,
      const std::string& licenseServer,
      std::function<void()> onSet,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Saving license server setting.");
   QStringList args;

   args.push_back(QString::fromStdString(licenseServer));
   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("license-server"), args, title, msg,
         [onSet, onError, onCancel, title, msg, pParentWidget](
            const json::Object& json, core::activation::LicError code) {

            switch (code)
            {
            case core::activation::LicError::OK:
               onSet();
               break;
            default:
               LicenseCommand::showDetailedErrorMsgBox(pParentWidget, json, title, msg);
               onError();
               break;
            }
         },
         [onError]() { // onError
            onError();
         },
         [onCancel]() { // onCancel
            onCancel();
         });
}

Error LicenseEngine::activateLicenseKey(
      QWidget* pParentWidget,
      const std::string& licenseKey,
      std::function<void()> onSet,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Activating license key");

   QStringList args;
   args.push_back(QString::fromStdString(licenseKey));

   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("activate"), args, title, msg, 0/*showDialogDelayMs*/,
         [pParentWidget, onSet, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {

            switch (code)
            {
            case core::activation::LicError::OK:
               {
                  // check if the key that was activated has expired
                  std::string status;
                  Error error = core::json::readObject(json, "status", &status);
                  if (error)
                  {
                     showError(pParentWidget, title,
                               tr("Unable to determine license key expiration status"), QString());
                     onSet(); // in this unlikely scenario we've activated a key but response is
                              // missing some needed metadata
                     return;
                  }
                  if (status == "expired")
                  {
                     showError(pParentWidget, title, tr("License key has expired."), QString());
                     onSet(); // we did activate (though the key is expired)
                     return;
                  }
                  else if (status == "evaluation")
                  {
                     showError(pParentWidget, title, tr("Tried to activate with evaluation key"), QString());
                     return;
                  }
                  else if (status == "activated")
                  {
                     onSet();
                     return;
                  }
                  else
                  {
                     showError(pParentWidget, title, tr("Unknown activation status"), QString());
                     return;
                  }
               }
            case core::activation::LicError::INET:
               showError(
                     pParentWidget, title,
                     tr("Connection to Server Failed"),
                     tr("Ensure that you have a working Internet connection and that you've "
                        "configured any required proxies.\n\nIf this computer cannot be "
                        "connected to the Internet, please use the \"Offline Activation\" "
                        "button, instead."));
               break;
            case core::activation::LicError::FAIL:
               showError(
                     pParentWidget, title,
                     tr("Activation failed"),
                     tr("Please check that you have entered the product key correctly and try again."));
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

Error LicenseEngine::deactivateLicenseKey(
      QWidget* pParentWidget,
      std::function<void()> onDeactivated,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Deactivating license key");

   QStringList args;

   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("deactivate"), args, title, msg, 0/*showDialogDelayMs*/,
         [pParentWidget, onDeactivated, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               onDeactivated();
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

Error LicenseEngine::clearLicenseServer(
      QWidget* pParentWidget,
      std::function<void()> onServerCleared,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Clearing license server");

   QStringList args;

   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("clear-license-server"), args, title, msg,
         [pParentWidget, onServerCleared, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               onServerCleared();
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

core::Error LicenseEngine::activateOfflineRequest(
      QWidget* pParentWidget,
      const QString& key,
      std::function<void(const QString& requestText)> onGenerated,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Generating Offline Activation Request");

   QStringList args;
   args.push_back(key);
   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("activate-offline-request"), args, title, msg,
         [pParentWidget, onGenerated, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               {
                  std::string request;
                  Error error = core::json::readObject(json, "request", &request);
                  if (error)
                  {
                     showError(pParentWidget, title,
                               tr("Unable to generate offline request."),
                               tr("Request not received."));
                     return;
                  }
                  onGenerated(QString::fromStdString(request));
               }
               break;

            default:
               showError(pParentWidget, title,
                         tr("Unable to generate offline request."),
                         tr("Please double-check the license key."));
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

core::Error LicenseEngine::activateOffline(
      QWidget* pParentWidget,
      const std::string& activationFile,
      std::function<void()> onActivated,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Activating Offline");

   QStringList args;
   args.push_back(QString::fromStdString(activationFile));
   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("activate-offline"), args, title, msg,
         [pParentWidget, onActivated, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               onActivated();
               break;

            case core::activation::LicError::PKEY:
               showError(pParentWidget, title,
                         tr("Unable to activate with the selected file."),
                         tr("Please check that the file contains the text obtained "
                            "from the offline activation tool, that you have "
                            "not previously used that file to activate, and you are "
                            "using the file no later than two weeks after it was."
                            "created."));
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

core::Error LicenseEngine::deactivateOffline(
         QWidget* pParentWidget,
         std::function<void(const QString& requestText)> onDeactivated,
         std::function<void()> onError,
         std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Deactivating Offline");

   QStringList args;
   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("deactivate-offline"), args, title, msg,
         [pParentWidget, onDeactivated, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               {
                  std::string request;
                  Error error = core::json::readObject(json, "request", &request);
                  if (error)
                  {
                     showError(pParentWidget, title,
                               tr("Unable to generate offline deactivation request."),
                               tr("Request not received."));
                     onError();
                  }
                  onDeactivated(QString::fromStdString(request));
               }
               break;

            default:
               showError(pParentWidget, title,
                         tr("Unable to generate offline deactivation request."),
                         tr("Please contact RStudio Support to have license key deactivated."));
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

core::Error LicenseEngine::extendTrial(
         QWidget* pParentWidget,
         const std::string& key,
         std::function<void()> onExtended,
         std::function<void()> onError,
         std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Extending Evaluation");

   QStringList args;
   args.push_back(QString::fromStdString(key));

   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("extend-evaluation"), args, title, msg, 0/*showDialogDelayMs*/,
         [pParentWidget, onExtended, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {

            switch (code)
            {
            case core::activation::LicError::OK:
               onExtended();
               break;
            case core::activation::LicError::INET:
               showError(
                     pParentWidget, title,
                     tr("Connection to Server Failed"),
                     tr("Ensure that you have a working Internet connection and that you've "
                        "configured any required proxies.\n\nIf this computer cannot be "
                        "connected to the Internet, please use the \"Offline Evaluation Extension\" "
                        "button, instead."));
               break;
            case core::activation::LicError::MUST_USE_TRIAL:
            case core::activation::LicError::ALREADY_VERIFIED_TRIAL:
               showError(
                     pParentWidget, title,
                     tr("Unable to extend the evaluation"),
                     tr("Please check you have entered the key correctly and try again. If it "
                        "continues to fail, click the \"Offline Evaluation Extension\" button "
                        "and follow those instructions to request an offline evaluation extension "
                        "from RStudio support."));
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

core::Error LicenseEngine::activateOfflineTrialRequest(
      QWidget* pParentWidget,
      std::function<void(const QString& requestText)> onGenerated,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Generating Offline Evaluation Request");

   QStringList args;
   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("begin-evaluation-request"), args, title, msg,
         [pParentWidget, onGenerated, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               {
                  std::string request;
                  Error error = core::json::readObject(json, "request", &request);
                  if (error)
                  {
                     showError(pParentWidget, title,
                               tr("Unable to generate offline evaluation request."),
                               tr("Request not received."));
                     return;
                  }
                  onGenerated(QString::fromStdString(request));
               }
               break;

            default:
               showError(pParentWidget, title,
                         tr("Unable to generate offline evaluation request."),
                         tr("Please try again and contact RStudio support if it continues to fail."));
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

core::Error LicenseEngine::activateOfflineTrial(
      QWidget* pParentWidget,
      const std::string& activationFile,
      std::function<void()> onActivated,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Activating Offline Evaluation");

   QStringList args;
   args.push_back(QString::fromStdString(activationFile));
   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("begin-evaluation-offline"), args, title, msg,
         [pParentWidget, onActivated, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               onActivated();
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

core::Error LicenseEngine::extendOfflineTrialRequest(
      QWidget* pParentWidget,
      std::function<void(const QString& requestText)> onGenerated,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Generating Offline Evaluation Extension Request");

   QStringList args;
   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("extend-evaluation-request"), args, title, msg,
         [pParentWidget, onGenerated, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               {
                  std::string request;
                  Error error = core::json::readObject(json, "request", &request);
                  if (error)
                  {
                     showError(pParentWidget, title,
                               tr("Unable to generate offline evaluation extension request."),
                               tr("Request not received."));
                     return;
                  }
                  onGenerated(QString::fromStdString(request));
               }
               break;

            default:
               showError(pParentWidget, title,
                         tr("Unable to generate offline evaluation extension request."),
                         tr("Please try again and contact RStudio support if it continues to fail."));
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

core::Error LicenseEngine::extendOfflineTrialFile(
      QWidget* pParentWidget,
      const std::string& activationFile,
      std::function<void()> onExtended,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Extending Offline Evaluation");

   QStringList args;
   args.push_back(QString::fromStdString(activationFile));
   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("extend-evaluation-offline"), args, title, msg,
         [pParentWidget, onExtended, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               onExtended();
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

core::Error LicenseEngine::extendOfflineTrialKey(
      QWidget* pParentWidget,
      const std::string& key,
      std::function<void()> onExtended,
      std::function<void()> onError,
      std::function<void()> onCancel)
{
   QString title = desktop::activation().editionName();
   QString msg = tr("Extending Offline Evaluation With a Key");

   QStringList args;
   args.push_back(QString::fromStdString(key));
   return pLicenseInvoker_->runLicenseJSONCommand(
         pParentWidget, QStringLiteral("extend-evaluation-offline"), args, title, msg,
         [pParentWidget, onExtended, onError, onCancel, title, msg](
            const json::Object& json, core::activation::LicError code) {
            switch (code)
            {
            case core::activation::LicError::OK:
               onExtended();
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

bool LicenseEngine::proxySetByAdmin() const
{
   return proxySetByAdmin_;
}

QString LicenseEngine::getProxy() const
{
   return QString::fromStdString(licenseManager_.proxy);
}

void LicenseEngine::setProxy(const QString& proxy)
{
   licenseManager_.proxy = proxy.toUtf8().constData();
   desktop::optionsPro().setLicenseProxy(licenseManager_.proxy);
}

int LicenseEngine::getDaysLeft() const
{
   return daysLeft_;
}

bool LicenseEngine::getHasNoTrial() const
{
   return hasNoTrial_;
}

bool LicenseEngine::getUnverifiedTrial() const
{
   return trialType_ == TrialType::UNVERIFIED;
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
   args.push_back(QString::fromStdString(licenseFilePath.absolutePath()));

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
