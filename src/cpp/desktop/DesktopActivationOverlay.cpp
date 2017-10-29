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

#include <QApplication>
#include <QMessageBox>
#include <QPushButton>

#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/activation/Activation.hpp>
#include <core/Error.hpp>
#include <core/PeriodicCommand.hpp>
#include <core/system/Environment.hpp>
#include <core/system/ShellUtils.hpp>
#include <core/system/System.hpp>
#include <core/SafeConvert.hpp>

#include "DesktopUtils.hpp"
#include "DesktopLicenseDialogPro.hpp"
#include "DesktopOptions.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {
namespace activation {

namespace {

const int kWarningWindowDays = 15;
const int kGracePeriodDays = 30;

#define kLicenseTypeLocal                    "local"
#define kLicenseTypeRemote                   "remote"

class ProcessOps : boost::noncopyable, public core::system::ProcessOperations
{
public:
   ProcessOps() { }

private:
   virtual Error writeToStdin(const std::string& input, bool eof) {
      return systemError(boost::system::errc::not_supported, ERROR_LOCATION);
   }
   virtual Error ptySetSize(int cols, int rows) {
      return systemError(boost::system::errc::not_supported, ERROR_LOCATION);
   }
   virtual Error ptyInterrupt() {
      return systemError(boost::system::errc::not_supported, ERROR_LOCATION);
   }
   virtual Error terminate() {
      return systemError(boost::system::errc::not_supported, ERROR_LOCATION);
   }
   virtual PidType getPid() {
      LOG_ERROR_MESSAGE("Unexpected call to ProcessOperations::getPid");
      return -1;
   }
};

void showErrorMsg(const std::string& message)
{
   LOG_ERROR_MESSAGE(message);
   if (desktop::options().runDiagnostics())
      return;

   QMessageBox errorMsg(safeMessageBoxIcon(QMessageBox::Critical),
                        QString::fromUtf8("RStudio Pro"),
                        QString::fromUtf8(message.c_str()));
   errorMsg.addButton(new QPushButton(QString::fromUtf8("Close")),
                      QMessageBox::AcceptRole);
   errorMsg.exec();
}

int timerValue(int hours, int minutes, int seconds)
{
   return (hours * 60 * 60 * 1000) + (minutes * 60 * 1000) + (seconds * 1000);
}

// how often to revalidate local license key
int localRefreshIntervalMS()
{
   return timerValue(12 /*hours*/, 0 /*minutes*/, 30 /*seconds*/);
}

// how often to test known license status
int checkLicenseIntervalMS()
{
   return timerValue(0 /*hours*/, 0 /*minutes*/, 10 /*seconds*/);
}

} // anonymous namespace

DesktopActivation& activation()
{
   static DesktopActivation singleton;
   return singleton;
}

DesktopActivation::DesktopActivation() : pLicenseManagerProcess_(NULL)
{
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

bool DesktopActivation::getInitialLicense(const QStringList& arguments,
                                          const core::FilePath& installPath,
                                          bool devMode)
{
   return getInitialLicenseImpl(arguments, installPath, devMode);
}

void DesktopActivation::showLicenseDialog()
{
   if (!desktop::options().runDiagnostics())
      desktop::activation::showLicenseDialog();
}

bool DesktopActivation::hasLicenseLostSignal() const
{
   return true;
}

// Private implementation below here to simplify merging with Open Source
/////////////////////////////////////////////////////////////////////////

bool DesktopActivation::getInitialLicenseImpl(const QStringList& arguments,
                                              const core::FilePath& installPath,
                                              bool devMode)
{
   desktop::optionsPro().initFromCommandLine(arguments);

   if (!DesktopActivation::findLicenseManagerPath(installPath, devMode))
   {
      core::activation::setLicenseExpired();
      showErrorMsg("Required product component not found.");
      return false;
   }

   licenseManager_.proxy = desktop::optionsPro().getLicenseProxy();
   licenseManager_.mode = desktop::optionsPro().getLicenseMode();
   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN)
   {
      // invoke "license-manager initialize --userspace"
      Error error = rstudio::core::activation::initialize(licenseManager_, true /*userspace*/);
      if (error)
      {
         LOG_ERROR(error);
         core::activation::setLicenseExpired();
         showErrorMsg("Unable to initialize license system.");
         return false;
      }
   }

   if (desktop::optionsPro().editLicense())
   {
      if (!desktop::options().runDiagnostics())
         desktop::activation::showLicenseDialog();
   }

   setLicenseManagerFromEnvironment();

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

      updateLicenseState();

      // schedule periodic additional updates
      updateLicenseTimer_.reset(new QTimer());
      connect(updateLicenseTimer_.get(), SIGNAL(timeout()), this, SLOT(onUpdateLicenseState()));
      updateLicenseTimer_->start(localRefreshIntervalMS());
   }
   else if (licenseManager_.mode == core::activation::LICENSE_REMOTE)
   {
      // acquire our initial lease on the floating license
      acquireLicense();
      
      // schedule periodic tests of license state (to catch losing the lease)
      checkLicenseTimer_.reset(new QTimer());
      connect(checkLicenseTimer_.get(), SIGNAL(timeout()), this, SLOT(onCheckLicense()));
      checkLicenseTimer_->start(checkLicenseIntervalMS()); 
   }
   else
   {
      core::activation::setLicenseExpired();
      showErrorMsg("Unsupported license type.");
      return false;
   }

   if (!allowProductUsage())
   {
      // TODO (gary) show licensing dialog so user can enter product key,
      // or licensing server, etc. After that, must restart.
      std::string message = licenseStatus();
      if (message.empty())
         message = "No RStudio Pro License available.";
      showErrorMsg(message);
      return false;
   }
   return true;
}

void DesktopActivation::acquireLicense()
{
   // Floating license server keeps running once started. We supply a function to
   // perform the startup.
   core::activation::acquireLicense(
      licenseManager_,
      safe_convert::numberToString(desktop::optionsPro().getLicenseServerRetrySeconds()),
      boost::bind(&DesktopActivation::runLicenseManager, this, _1, _2, _3, _4));
}

bool DesktopActivation::updateLicenseState()
{
   return core::activation::updateLicenseState(licenseManager_);
}

void DesktopActivation::onUpdateLicenseState()
{
   updateLicenseState();
   if (!allowProductUsage())
   {
      updateLicenseTimer_->stop();
      emit licenseLost(QString::fromUtf8(currentLicenseStateMessage().c_str()));
   }
}

void DesktopActivation::onCheckLicense()
{
   if (!allowProductUsage())
   {
      checkLicenseTimer_->stop();
      emit licenseLost(QString::fromUtf8(currentLicenseStateMessage().c_str()));
   }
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
   cb_ = cb;

   QStringList argList;
   BOOST_FOREACH(const std::string& arg, args)
   {
      argList.push_back(QString::fromUtf8(arg.c_str()));
   }

   if (options.workingDir.empty())
   {
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE("Cannot start license manager with incomplete path");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   pLicenseManagerProcess_->setWorkingDirectory(
      QString::fromUtf8(options.workingDir.absolutePath().c_str()));

   // QProcess doesn't find the program with just the executable name, even in the same
   // path we tell it to use as working-dir
   core::FilePath fullExe = options.workingDir.complete(exe);

   connect(pLicenseManagerProcess_,
                         SIGNAL(finished(int, QProcess::ExitStatus)),
                         this, SLOT(onLicenseManagerExited(int, QProcess::ExitStatus)));
   connect(pLicenseManagerProcess_,
                         SIGNAL(readyReadStandardOutput()),
                         this, SLOT(onReadyReadStdOut()));
   connect(pLicenseManagerProcess_,
                         SIGNAL(readyReadStandardError()),
                         this, SLOT(onReadyReadStdErr()));
   connect(pLicenseManagerProcess_,
                         SIGNAL(started()),
                         this, SLOT(onLicenseManagerStarted()));

   pLicenseManagerProcess_->start(QString::fromUtf8(fullExe.absolutePath().c_str()), argList);

   // The user-interface hasn't been shown yet, block briefly to confirm availability of a lease
   // before we let it start.
   if (!pLicenseManagerProcess_->waitForReadyRead(2000))
   {
      QMessageBox waitingMsg(safeMessageBoxIcon(QMessageBox::Information),
               QString::fromUtf8("RStudio Pro"),
               QString::fromUtf8("Trying to obtain a license from license server..."));
      waitingMsg.addButton(new QPushButton(QString::fromUtf8("Cancel")),
                           QMessageBox::AcceptRole);
      waitingMsg.show();
      while (waitingMsg.isVisible() && !core::activation::leaseResponse())
      {
         QApplication::processEvents();
      }
      if (waitingMsg.isVisible())
         waitingMsg.close();
      if (!core::activation::leaseResponse())
      {
         LOG_ERROR_MESSAGE("License server didn't respond.");
         pLicenseManagerProcess_->close();
         delete pLicenseManagerProcess_;
         pLicenseManagerProcess_ = NULL;
         return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
      }
   }
   return Success();
}

void DesktopActivation::onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus)
{
   LOG_INFO_MESSAGE("license-manager exited");
   if (cb_.onExit)
   {
      cb_.onExit(exitCode);
      cb_ = core::system::ProcessCallbacks();
   }
}

void DesktopActivation::onReadyReadStdOut()
{
   if (cb_.onStdout)
   {
      ProcessOps ops;
      std::string output = pLicenseManagerProcess_->readAllStandardOutput().constData();
      cb_.onStdout(ops, output);
   }
}

void DesktopActivation::onReadyReadStdErr()
{
   if (cb_.onStderr)
   {
      ProcessOps ops;
      std::string output = pLicenseManagerProcess_->readAllStandardError().constData();
      cb_.onStderr(ops, output);
   }
}

void DesktopActivation::onLicenseManagerStarted()
{
   LOG_INFO_MESSAGE("license-manager started");
}

bool DesktopActivation::findLicenseManagerPath(const core::FilePath& installPath, bool devMode)
{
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
   licenseManager_.licenseManagerPath = activationPath;

   // if the license manager doesn't exist then we are unlicensed
   if (!licenseManager_.licenseManagerPath.exists())
   {
      return false;
   }
   return true;
}

void DesktopActivation::setLicenseManagerFromEnvironment()
{
   // once license mode is known, we no longer pay attention to these
   // environment variables; they are intended as an optional first-time
   // configuration technique
   if (licenseManager_.mode == core::activation::LICENSE_UNKNOWN)
   {
      // If license mode hasn't been set, set from optional environment variables. These could
      // be pushed by a system-management tool.
      std::string initialMode = core::system::getenv("RSTUDIO_PRO_LICENSE_MODE");
      if (initialMode == kLicenseTypeLocal)
      {
         licenseManager_.mode = core::activation::LICENSE_LOCAL;
      }
      else if (initialMode == kLicenseTypeRemote)
      {
         // must also supply URL of license-server
         licenseManager_.licenseServer = core::system::getenv("RSTUDIO_PRO_LICENSE_SERVER");
         if (!licenseManager_.licenseServer.empty())
         {
            Error error = rstudio::core::activation::setLicenseServer(licenseManager_);
            if (error)
            {
               LOG_ERROR(error);
            }
            else
            {
               licenseManager_.mode = core::activation::LICENSE_REMOTE;
            }
         }
      }
      else
      {
         LOG_ERROR_MESSAGE("Ignoring unknown RSTUDIO_PRO_LICENSE_MODE environment value");
      }

      if (licenseManager_.mode != core::activation::LICENSE_UNKNOWN)
      {
         desktop::optionsPro().setLicenseMode(licenseManager_.mode);
      }

      licenseManager_.proxy = core::system::getenv("RSTUDIO_PRO_LICENSE_PROXY");
      desktop::optionsPro().setLicenseProxy(licenseManager_.proxy);
   }
}

} // namespace activation
} // namespace desktop
} // namespace rstudio
