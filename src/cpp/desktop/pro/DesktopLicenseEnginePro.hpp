/*
 * DesktopLicenseEnginePro.hpp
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

#ifndef DESKTOP_LICENSE_ENGINE_PRO_HPP
#define DESKTOP_LICENSE_ENGINE_PRO_HPP

#include <core/activation/LicenseManager.hpp>

#include <functional>

#include "pro/DesktopLicenseCommandPro.hpp"
#include "pro/DesktopLocalLicensePro.hpp"
#include "pro/DesktopRemoteLicensePro.hpp"

namespace rstudio {
namespace desktop {

enum class TrialType { NONE, VERIFIED, UNVERIFIED, FILE };

/**
 * LicenseEngine: responsible for detecting and monitoring license status by launching
 * license-manager and parsing the results.
 */
class LicenseEngine : public QObject
{
   Q_OBJECT

public Q_SLOTS:
   // Kick off license-system initialization and detection; when this completes it will
   // do one of the following:
   //
   // * show the Manage License dialog (i.e. no license or trial was detected)
   //
   // * show an error message dialog then quit (something seriously broken)
   //
   // * launch the first session (if there isn't already a main window)
   //
   // * resume normal operation of the application (i.e. a license was detected and we
   //   already have a main window)
   //
   void detectLicense();

public:
   LicenseEngine();
   ~LicenseEngine() override = default;

   // Locate license manager
   bool locateLicenseManager(
         const QStringList& arguments,
         const core::FilePath& installPath,
         bool devMode);

   bool allowProductUsage(core::activation::LicError* pLicError);
   std::string currentLicenseStateMessage(bool includeNonAlert = false);
   std::string licenseStatus();
   core::FilePath licenseManagerPath() const;

   // license engine tracks if we have a main window; used to know if we're performing a
   // licensing operation in the context of starting up, or in the context where we've already
   // got a window/session.
   void setMainWindow(QWidget* pMainWindow);

   core::activation::LicenseMode getLicenseMode() const;
   QString getLicenseKey() const;
   QString getLicenseServer() const;
   QString getLicensee() const;
   QString getLicenseFile() const;

   bool proxySetByAdmin() const;
   QString getProxy() const;
   void setProxy(const QString& proxy);

   int getDaysLeft() const;
   bool getHasNoTrial() const;
   bool getUnverifiedTrial() const;
   TrialType getTrialType() const;

   void releaseLicense();

   // Query license-manager for the saved license server. Returns an empty string if no
   // license server is set.
   core::Error getSavedLicenseServer(
         QWidget* pParentWidget,
         std::function<void(const std::string& server)> onGotServer,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Set the server used to get a floating-license.
   core::Error setLicenseServer(
         QWidget* pParentWidget,
         const std::string& licenseServer,
         std::function<void()> onSet,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Activate with a license key
   core::Error activateLicenseKey(
         QWidget* pParentWidget,
         const std::string& licenseKey,
         std::function<void()> onSet,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Deactivate current license key
   core::Error deactivateLicenseKey(
         QWidget* pParentWidget,
         std::function<void()> onDeactivated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Clear license server
   core::Error clearLicenseServer(
         QWidget* pParentWidget,
         std::function<void()> onServerCleared,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Generate an offline activation request
   core::Error activateOfflineRequest(
         QWidget* pParentWidget,
         const QString& key,
         std::function<void(const QString& requestText)> onGenerated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Perform offline activation
   core::Error activateOffline(
         QWidget* pParentWidget,
         const std::string& activationFile,
         std::function<void()> onActivated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Perform offline deactivation
   core::Error deactivateOffline(
         QWidget* pParentWidget,
         std::function<void(const QString& requestText)> onDeactivated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Perform trial extension
   core::Error extendTrial(
         QWidget* pParentWidget,
         const std::string& key,
         std::function<void()> onExtended,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Generate an offline trial activation request
   core::Error activateOfflineTrialRequest(
         QWidget* pParentWidget,
         std::function<void(const QString& requestText)> onGenerated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Perform offline activation
   core::Error activateOfflineTrial(
         QWidget* pParentWidget,
         const std::string& activationFile,
         std::function<void()> onActivated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Generate an offline trial extension request
   core::Error extendOfflineTrialRequest(
         QWidget* pParentWidget,
         std::function<void(const QString& requestText)> onGenerated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Perform offline extension
   core::Error extendOfflineTrialFile(
         QWidget* pParentWidget,
         const std::string& activationFile,
         std::function<void()> onActivated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Perform offline extension of an unverified trial
   core::Error extendOfflineTrialKey(
         QWidget* pParentWidget,
         const std::string& key,
         std::function<void()> onActivated,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Install a license file
   core::Error installLicenseFile(
         QWidget* pParentWidget,
         const core::FilePath& licenseFilePath,
         std::function<void()> onInstalled,
         std::function<void()> onError,
         std::function<void()> onCancel);

   // Remove license file
   core::Error removeLicenseFile(
         QWidget* pParentWidget,
         std::function<void()> onRemoved,
         std::function<void()> onError,
         std::function<void()> onCancel);

   QWidget* getMainWindow();

   void showLicenseDialog(bool showQuitButton);

   const core::activation::LicenseManager& getLicenseManager();

private:
   // steps performed to initialize license system and check for a license

   // license-manager initialize (if needed)
   void initializeLicenseSystem();

   // look for a license key
   void checkForLicenseKey();

   // look for license-server configured by administrator
   void checkServerAdminConfig();

   // auto-detect a license-server
   void autodetectServer();

   // finally, see if we have a valid license based on detected configuration
   void checkLicenseStatus();

   // show a messagebox then exit the program
   void emitLaunchError(QString message);

   // exit the program
   void emitLaunchError();

private:
   core::activation::LicenseManager licenseManager_;
   std::shared_ptr<LicenseCommand> pLicenseInvoker_;
   std::unique_ptr<License> pLicense_;
   QString licenseKey_;
   QString licenseFile_;
   QString licensee_;
   QWidget* pMainWindow_ = nullptr;
   bool proxySetByAdmin_ = false;
   int daysLeft_ = 0;

   // if true, there is no trial (expired or otherwise)
   bool hasNoTrial_ = false;

   TrialType trialType_ = TrialType::NONE;
};

} // namespace desktop
} // namespace rstudio

#endif // DESKTOP_LICENSE_ENGINE_PRO_HPP
