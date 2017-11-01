/*
 * DesktopRemoteLicensePro.cpp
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

#include "DesktopRemoteLicensePro.hpp"

#include <QApplication>
#include <QMessageBox>
#include <QPushButton>

#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/activation/Activation.hpp>
#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/activation/LicenseManager.hpp>

#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {
namespace pro {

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

} // anonymous namespace

DesktopRemoteLicense::DesktopRemoteLicense() : pLicenseManagerProcess_(NULL)
{
}

void DesktopRemoteLicense::acquireLicense(const core::activation::LicenseManager& licenseManager,
                                          int checkLicenseIntervalMS)
{
   // Floating license server keeps running once started. We supply a function to
   // perform the startup.
   core::activation::acquireLicense(
      licenseManager,
      safe_convert::numberToString(desktop::optionsPro().getLicenseServerRetrySeconds()),
      boost::bind(&DesktopRemoteLicense::runLicenseManager, this, _1, _2, _3, _4));

   // schedule periodic tests of license state (to catch losing the lease)
   checkLicenseTimer_.reset(new QTimer());
   connect(checkLicenseTimer_.get(), SIGNAL(timeout()), this, SLOT(onCheckLicense()));
   checkLicenseTimer_->start(checkLicenseIntervalMS);
}

// adapter from Qt Process Handling to core::activation::RunProgramFunction
core::Error DesktopRemoteLicense::runLicenseManager(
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

void DesktopRemoteLicense::onCheckLicense()
{
   if (!activation::activation().allowProductUsage())
   {
      checkLicenseTimer_->stop();
      activation::activation().emitLicenseLostSignal();
   }
}

void DesktopRemoteLicense::onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus)
{
   LOG_INFO_MESSAGE("license-manager exited");
   if (cb_.onExit)
   {
      cb_.onExit(exitCode);
      cb_ = core::system::ProcessCallbacks();
   }
}

void DesktopRemoteLicense::onReadyReadStdOut()
{
   if (cb_.onStdout)
   {
      ProcessOps ops;
      std::string output = pLicenseManagerProcess_->readAllStandardOutput().constData();
      cb_.onStdout(ops, output);
   }
}

void DesktopRemoteLicense::onReadyReadStdErr()
{
   if (cb_.onStderr)
   {
      ProcessOps ops;
      std::string output = pLicenseManagerProcess_->readAllStandardError().constData();
      cb_.onStderr(ops, output);
   }
}

} // namespace pro
} // namespace desktop
} // namespace rstudio
