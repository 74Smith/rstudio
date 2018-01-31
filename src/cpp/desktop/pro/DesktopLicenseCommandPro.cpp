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
#include <QPushButton>

#include <boost/bind.hpp>
#include <boost/foreach.hpp>

#include <core/activation/Activation.hpp>
#include <core/Error.hpp>
#include <core/SafeConvert.hpp>
#include <core/activation/LicenseManager.hpp>

#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
#include "pro/DesktopUtilsPro.hpp"

using namespace rstudio::core;

namespace rstudio {
namespace desktop {

namespace {

const int kShowDialogDelayMs = 1500;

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

core::Error DesktopLicenseCommand::runCommand(
      const core::activation::LicenseManager& licenseManager,
      const std::string& command,
      const std::vector<std::string>& args,
      const std::string& title,
      const std::string& message,
      std::function<void(const std::string&)> onDone,
      std::function<void()> onCancel)
{
   if (licenseManagerProcess_.state() != QProcess::NotRunning)
   {
      LOG_ERROR_MESSAGE("Trying to start simultaneous license-manager command");
      return systemError(boost::system::errc::invalid_argument, ERROR_LOCATION);
   }
   
   title_ = title;
   message_ = message;
   onDone_ = onDone;
   onCancel_ = onCancel;
   response_.clear();
   commandFinished_ = false;
   cancel_ = false;
   
   QStringList argList;
   argList.push_back(QString::fromStdString(command));
   for (auto arg : args)
   {
      argList.push_back(QString::fromStdString(arg));
   }
   
   if (!licenseManager.proxy.empty())
   {
      std::string proxyOpt = "--proxy=";
      proxyOpt += licenseManager.proxy;
      argList.push_back(QString::fromStdString(proxyOpt));
   }
   
   licenseManagerProcess_.setWorkingDirectory(
            QString::fromStdString(licenseManager.licenseManagerPath.parent().absolutePath()));
   
   stalledTimer_.start(kShowDialogDelayMs);
   licenseManagerProcess_.start(
            QString::fromStdString(licenseManager.licenseManagerPath.absolutePath()),
            argList);

   return Success();
}

void DesktopLicenseCommand::onLicenseManagerExited(int exitCode, QProcess::ExitStatus exitStatus)
{
   if (cancel_)
      return;
   
   commandFinished_ = true;
   stalledTimer_.stop();
   if (pWaitingMsgBox_ && pWaitingMsgBox_->isVisible())
   {
      pWaitingMsgBox_->close();
      pWaitingMsgBox_.reset();
   }
   onDone_(response_);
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
   pWaitingMsgBox_.reset(new QMessageBox(safeMessageBoxIcon(QMessageBox::Information),
                                         QString::fromStdString(title_),
                                         QString::fromStdString(message_),
                                         QMessageBox::Close));
   
   connect(pWaitingMsgBox_.get(), &QDialog::finished,
           this, &DesktopLicenseCommand::onWaitingDialogFinished);
   pWaitingMsgBox_->show();
}

void DesktopLicenseCommand::onWaitingDialogFinished(int result)
{
   if (commandFinished_)
   {
      // closed because we got a response, not by user action
      return;
   }

   switch (result)
   {
   case QMessageBox::Rejected:
   default:
      cancel_ = true;
      licenseManagerProcess_.terminate();
      onCancel_();
      break;
   }
}

} // namespace desktop
} // namespace rstudio
