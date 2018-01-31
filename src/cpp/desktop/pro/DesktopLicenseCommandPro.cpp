/*
 * DesktopLicenseCommandPro.cpp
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

#include "DesktopLicenseCommandPro.hpp"

#include <QApplication>

#include <boost/bind.hpp>

#include <core/activation/Activation.hpp>
#include <core/SafeConvert.hpp>

#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
#include "pro/DesktopUtilsPro.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

namespace {

const int kShowDialogDelayMs = 1200;

}

DesktopLicenseCommand::DesktopLicenseCommand()
{
   connect(&stalledTimer_, &QTimer::timeout, this, &DesktopLicenseCommand::onStalled);
   stalledTimer_.setSingleShot(true);
   
   licenseManagerProcess_.setProcessChannelMode(QProcess::SeparateChannels);
   connect(&licenseManagerProcess_,
           SIGNAL(finished(int, QProcess::ExitStatus)),
           this, SLOT(onLicenseManagerExited(int, QProcess::ExitStatus)));
   connect(&licenseManagerProcess_, &QProcess::readyReadStandardOutput,
           this, &DesktopLicenseCommand::onReadyReadStdOut);
   connect(&licenseManagerProcess_, &QProcess::readyReadStandardError,
           this, &DesktopLicenseCommand::onReadyReadStdErr);
}

DesktopLicenseCommand::~DesktopLicenseCommand()
{
   abort();
}

core::Error DesktopLicenseCommand::runCommand(
      QWidget* pParent,
      const QString& command,
      const QStringList& args,
      const QString& title,
      const QString& message,
      std::function<void(const std::string&)> onDone,
      std::function<void()> onCancel)
{
   if (licenseManagerProcess_.state() != QProcess::NotRunning)
   {
      LOG_ERROR_MESSAGE("Trying to start simultaneous license-manager command");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }

   pParentWidget_ = pParent;
   title_ = title;
   message_ = message;
   onDone_ = onDone;
   onCancel_ = onCancel;
   response_.clear();
   commandFinished_ = false;
   abort_ = false;

   QStringList argList = args;
   argList.push_front(command);
   
   std::string proxy = desktop::activation().getLicenseManager().proxy;
   if (!proxy.empty())
   {
      std::string proxyOpt = "--proxy=";
      proxyOpt += proxy;
      argList.push_back(QString::fromStdString(proxyOpt));
   }

   FilePath licenseManagerPath = desktop::activation().getLicenseManager().licenseManagerPath;
   licenseManagerProcess_.setWorkingDirectory(
            QString::fromStdString(licenseManagerPath.parent().absolutePath()));

   stalledTimer_.start(kShowDialogDelayMs);
   licenseManagerProcess_.start(
            QString::fromStdString(licenseManagerPath.absolutePath()),
            argList);

   return Success();
}

bool DesktopLicenseCommand::isRunning() const
{
   return licenseManagerProcess_.state() != QProcess::NotRunning;
}

void DesktopLicenseCommand::onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus)
{
   Q_UNUSED(exitCode);
   Q_UNUSED(exitStatus);

   commandFinished_ = true;
   stalledTimer_.stop();

   if (pWaitingMsgBox_ && pWaitingMsgBox_->isVisible())
   {
      pWaitingMsgBox_->close();
      pWaitingMsgBox_.reset();
   }
   
   if (!abort_)
   {
      // don't fire callback if cancelled by user or aborted
      onDone_(response_);
   }
}

void DesktopLicenseCommand::onReadyReadStdOut()
{
   response_ += licenseManagerProcess_.readAllStandardOutput().constData();
}

void DesktopLicenseCommand::onReadyReadStdErr()
{
   std::string output = licenseManagerProcess_.readAllStandardError().constData();
   LOG_WARNING_MESSAGE(output);
}

void DesktopLicenseCommand::onStalled()
{
   pWaitingMsgBox_.reset(new QMessageBox(pParentWidget_));
   pWaitingMsgBox_->setIcon(safeMessageBoxIcon(QMessageBox::Information));
   pWaitingMsgBox_->setWindowTitle(title_);
   pWaitingMsgBox_->setText(message_);
   pWaitingMsgBox_->setStandardButtons(QMessageBox::Cancel);

   connect(pWaitingMsgBox_.get(), &QDialog::finished,
           this, &DesktopLicenseCommand::onWaitingDialogFinished);
   pWaitingMsgBox_->show();
}

void DesktopLicenseCommand::onWaitingDialogFinished(int result)
{
   if (commandFinished_ || abort_)
   {
      // closed because we got a response or programmatically aborted
      return;
   }

   switch (result)
   {
   case QMessageBox::Rejected:
   default:
      abort();
      onCancel_();
      break;
   }
}

void DesktopLicenseCommand::abort()
{
   abort_ = true;
   stalledTimer_.stop();

   if (pWaitingMsgBox_ && pWaitingMsgBox_->isVisible())
   {
      pWaitingMsgBox_->close();
      pWaitingMsgBox_.reset();
   }

    if (licenseManagerProcess_.state() != QProcess::NotRunning)
   {
#if Q_OS_WIN
      // terminate is gentler, but on Windows it sends WM_CLOSE and license-manager isn't
      // a GUI application
      licenseManagerProcess_.kill();
#else
      licenseManagerProcess_.terminate();
#endif
      licenseManagerProcess_.waitForFinished(100/*1/10th second*/);
      if (licenseManagerProcess_.state() != QProcess::NotRunning)
      {
         // We tried to be nice.
         licenseManagerProcess_.kill();
      }
   }
}

} // namespace desktop
} // namespace rstudio
