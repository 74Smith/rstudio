/*
 * DesktopRemoteLicensePro.cpp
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

#include "DesktopRemoteLicensePro.hpp"

#include <QApplication>

#include <boost/bind.hpp>

#include <core/activation/Activation.hpp>
#include <shared_core/SafeConvert.hpp>

#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
#include "pro/DesktopUtilsPro.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

namespace {

// how often license-manager will retry after failed lease-acquisition attempt
#define kRetryLeaseSeconds "5"

// how often to test floating license status (this is low-cost; the actual floating
// licensing logic is happening in a separate process every kRetryLeaseSeconds)
int checkLicenseIntervalMS()
{
   return timerValueMS(0 /*hours*/, 0 /*minutes*/, 1 /*seconds*/);
}

class ProcessOps : boost::noncopyable, public core::system::ProcessOperations
{
public:
   ProcessOps() = default;

private:
   Error writeToStdin(const std::string& input, bool eof) override {
      Q_UNUSED(input);
      Q_UNUSED(eof);
      return systemError(boost::system::errc::not_supported, ERROR_LOCATION);
   }
   Error ptySetSize(int cols, int rows) override {
      Q_UNUSED(cols);
      Q_UNUSED(rows);
      return systemError(boost::system::errc::not_supported, ERROR_LOCATION);
   }
   Error ptyInterrupt() override {
      return systemError(boost::system::errc::not_supported, ERROR_LOCATION);
   }
   Error terminate() override {
      return systemError(boost::system::errc::not_supported, ERROR_LOCATION);
   }
   PidType getPid() override {
      LOG_ERROR_MESSAGE("Unexpected call to ProcessOperations::getPid");
      return -1;
   }
};

} // anonymous namespace

RemoteLicense::~RemoteLicense()
{
   releaseLicense();
}

void RemoteLicense::acquireLicense()
{
   // Floating license server keeps running once started. We supply a function to
   // perform the startup.
   core::activation::acquireLicense(
      activation().getLicenseEngine().getLicenseManager(),
      kRetryLeaseSeconds,
      boost::bind(&RemoteLicense::runLicenseManager, this, _1, _2, _3, _4));

   // hide warning bar (this is never used to report floating license status)
   activation().emitUpdateLicenseWarningBarSignal(QString());
}

// adapter from Qt Process Handling to core::activation::RunProgramFunction
core::Error RemoteLicense::runLicenseManager(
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
   pLicenseManagerProcess_.reset(new QProcess());
   pLicenseManagerProcess_->setProcessChannelMode(QProcess::SeparateChannels);
   cb_ = cb;

   QStringList argList;
   for (const auto &arg : args)
   {
      argList.push_back(QString::fromStdString(arg));
   }

   if (options.workingDir.isEmpty())
   {
      core::activation::setLicenseExpired();
      LOG_ERROR_MESSAGE("Cannot start license manager with incomplete path");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   pLicenseManagerProcess_->setWorkingDirectory(
      QString::fromStdString(options.workingDir.getAbsolutePath()));

   // QProcess doesn't find the program with just the executable name, even in the same
   // path we tell it to use as working-dir
   core::FilePath fullExe = options.workingDir.completePath(exe);

   connect(pLicenseManagerProcess_.get(),
           SIGNAL(finished(int, QProcess::ExitStatus)),
           this, SLOT(onLicenseManagerExited(int, QProcess::ExitStatus)));
   connect(pLicenseManagerProcess_.get(), &QProcess::readyReadStandardOutput,
           this, &RemoteLicense::onReadyReadStdOut);
   connect(pLicenseManagerProcess_.get(), &QProcess::readyReadStandardError,
           this, &RemoteLicense::onReadyReadStdErr);

#ifdef Q_OS_WIN
   // On Windows, notify the license-manager to release lease via an Event
   std::string licenseToken = core::system::generateUuid(false);
   std::string licenseTokenOpt = "--lease-token=";
   licenseTokenOpt += licenseToken;
   argList.push_back(QString::fromStdString(licenseTokenOpt));
   hReleaseEvent_ = ::CreateEventA(NULL, TRUE, FALSE, licenseToken.c_str());
   if (!hReleaseEvent_)
   {
      LOG_ERROR(LAST_SYSTEM_ERROR());
   }
#endif

   // Obtaining the response from the initial lease request can take a while if there
   // are network issues, or server is having issues, etc. Check via a timer, and after
   // a brief period, show a status dialog giving user the option to wait or cancel.
   connect(&checkInitialLicenseTimer_, &QTimer::timeout,
           this, &RemoteLicense::onCheckForInitialLeaseResponse);
   checkInitialLicenseTimer_.start(0 /*fire when idle*/);

   startLeaseAcquisitionTimer_.restart();
   pLicenseManagerProcess_->start(QString::fromStdString(fullExe.getAbsolutePath()), argList);

   return Success();
}

void RemoteLicense::onCheckLicense()
{
   activation::LicError code = activation::LicError::OK;
   if (!activation().allowProductUsage(&code))
   {
      checkInitialLicenseTimer_.stop();
      recheckLicenseTimer_.stop();
      reacquireLease();
   }
}

void RemoteLicense::onLicenseManagerExited(int exitCode, QProcess::ExitStatus /*exitStatus*/)
{
   checkInitialLicenseTimer_.stop();
   recheckLicenseTimer_.stop();
   LOG_INFO_MESSAGE("license-manager exited");
   if (cb_.onExit)
   {
      cb_.onExit(exitCode);
      cb_ = core::system::ProcessCallbacks();
   }

   if (!closing_)
   {
      // if license-manager exited without us telling it to we need user to restart
      // RStudio to try and acquire a new lease (this should only happen if
      // license-manager has crashed or been killed by something else)
      activation().emitLaunchError(
               tr("There was a problem with the floating license "
                  "and %1 must exit.").arg(desktop::activation().editionName()));
   }
}

void RemoteLicense::onReadyReadStdOut()
{
   if (cb_.onStdout)
   {
      ProcessOps ops;
      std::string output = pLicenseManagerProcess_->readAllStandardOutput().constData();
      cb_.onStdout(ops, output);
   }
}

void RemoteLicense::onReadyReadStdErr()
{
   if (cb_.onStderr)
   {
      ProcessOps ops;
      std::string output = pLicenseManagerProcess_->readAllStandardError().constData();
      cb_.onStderr(ops, output);
   }
}

void RemoteLicense::onCheckForInitialLeaseResponse()
{
   if (core::activation::leaseResponse())
   {
      checkInitialLicenseTimer_.stop();
      disconnect(&checkInitialLicenseTimer_, &QTimer::timeout,
           this, &RemoteLicense::onCheckForInitialLeaseResponse);

      activation::LicError code = activation::LicError::OK;
      if (activation().allowProductUsage(&code))
      {
         dismissWaitDialog();
         if (!activation().getLicenseEngine().getMainWindow())
         {
            activation().emitLaunchFirstSession();
         }

         // schedule periodic tests of license state (to catch losing the lease)
         connect(&recheckLicenseTimer_, &QTimer::timeout, this, &RemoteLicense::onCheckLicense);
         recheckLicenseTimer_.start(checkLicenseIntervalMS());
      }
      else
      {
         // Show dialog; gives user option to wait while automatic retries happen, quit,
         // or show the license management dialog
         reacquireLease();
      }
   }
   else if (!haveWaitDialog() && startLeaseAcquisitionTimer_.hasExpired(1000 /*ms*/))
   {
      showWaitDialog();
   }
   else if (haveWaitDialog())
   {
      pLeaseWaitDialog_->updateStatus(activation::LicError::INET_TIMEOUT);
   }
}

void RemoteLicense::onKeepCheckingForLease()
{
   activation::LicError code = activation::LicError::OK;
   if (activation().allowProductUsage(&code))
   {
      checkInitialLicenseTimer_.stop();
      disconnect(&checkInitialLicenseTimer_, &QTimer::timeout,
           this, &RemoteLicense::onCheckForInitialLeaseResponse);

      dismissWaitDialog();

      if (!activation().getLicenseEngine().getMainWindow())
      {
         activation().emitLaunchFirstSession();
      }

      // schedule periodic tests of license state (to catch losing the lease)
      connect(&recheckLicenseTimer_, &QTimer::timeout, this, &RemoteLicense::onCheckLicense);
      recheckLicenseTimer_.start(checkLicenseIntervalMS());
   }
   else if(haveWaitDialog())
   {
      pLeaseWaitDialog_->updateStatus(code);
   }
}

void RemoteLicense::releaseLicense()
{
   closing_ = true;
   checkInitialLicenseTimer_.stop();
   recheckLicenseTimer_.stop();
   if (pLicenseManagerProcess_)
   {
      // shut down the license-manager so our lease is released
      if (pLicenseManagerProcess_->state() != QProcess::NotRunning)
      {
#ifdef Q_OS_WIN
         // QProcess::terminate doesn't do anything to a Windows console process, and ::kill
         // terminates the process without giving it a chance to release lease. So, we signal
         // it via a named event.
         if (hReleaseEvent_)
         {
            ::SetEvent(hReleaseEvent_);
            ::CloseHandle(hReleaseEvent_);
         }
         else
         {
            pLicenseManagerProcess_->kill();
         }
#else
         pLicenseManagerProcess_->terminate();
#endif
         pLicenseManagerProcess_->waitForFinished(100/*1/10th second*/);
         if (pLicenseManagerProcess_->state() != QProcess::NotRunning)
         {
            // We tried to be nice
            pLicenseManagerProcess_->kill();
         }
      }
   }
}

void RemoteLicense::showWaitDialog()
{
   preventAppQuitOnLastWindowClosed();
   pLeaseWaitDialog_.reset(new LeaseDialog(this, activation().getLicenseEngine().getMainWindow()));
   pLeaseWaitDialog_->setModal(true);
   pLeaseWaitDialog_->show();
}

bool RemoteLicense::haveWaitDialog() const
{
   return pLeaseWaitDialog_ != nullptr;
}

void RemoteLicense::dismissWaitDialog()
{
   if (pLeaseWaitDialog_)
   {
      pLeaseWaitDialog_->done(LeaseDialog::Accepted);
      pLeaseWaitDialog_.reset();
   }
}

void RemoteLicense::reacquireLease()
{
   showWaitDialog();

   // keep checking for a lease to be acquired
   connect(&checkInitialLicenseTimer_, &QTimer::timeout,
           this, &RemoteLicense::onKeepCheckingForLease);
   checkInitialLicenseTimer_.start(0 /*fire when idle*/);
}

} // namespace desktop
} // namespace rstudio
