/*
 * DesktopLicenseDialogPro.cpp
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

#include "DesktopLicenseDialogPro.hpp"

#include "ui_DesktopLicenseDialogPro.h"
#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
#include "pro/DesktopActivateDialogPro.hpp"
#include "pro/DesktopExtendTrialDialogPro.hpp"
#include "pro/DesktopLicenseServerDialogPro.hpp"

namespace rstudio {
namespace desktop {

DesktopLicenseDialogPro::DesktopLicenseDialogPro(QWidget *parent) :
   QDialog(parent),
   ui(new Ui::DesktopLicenseDialogPro)
{
   ui->setupUi(this);
   updateDisplay();

   connect(ui->extendTrialButton, &QPushButton::clicked,
           this, &DesktopLicenseDialogPro::extendTrial);
   connect(ui->activateButton, &QPushButton::clicked,
           this, &DesktopLicenseDialogPro::activate);
   connect(ui->serverButton, &QPushButton::clicked,
           this, &DesktopLicenseDialogPro::editServer);
   connect(ui->deactivateButton, &QPushButton::clicked,
           this, &DesktopLicenseDialogPro::deactivate);
   connect(ui->editServerButton, &QPushButton::clicked,
           this, &DesktopLicenseDialogPro::editServer);
   connect(ui->clearServerButton, &QPushButton::clicked,
           this, &DesktopLicenseDialogPro::clearServer);

   connect(ui->licenseTypeTab, &QTabWidget::currentChanged,
           this, &DesktopLicenseDialogPro::currentTabChanged);
}

DesktopLicenseDialogPro::~DesktopLicenseDialogPro()
{
   delete ui;
}

void DesktopLicenseDialogPro::updateDisplay()
{
   QString subtabName;
   auto mode = desktop::activation().getLicenseManager().getLicenseMode();
   switch (mode)
   {
   case core::activation::LICENSE_LOCAL:
   case core::activation::LICENSE_LOCAL_FILE:
      subtabName = QStringLiteral("keyPage");
      ui->licenseKeyStatusLabel->setText(
               QString::fromStdString(desktop::activation().getLicenseManager().licenseStatus()));
      ui->licenseKeyLineEdit->setText(desktop::activation().getLicenseManager().getLicenseKey());
      ui->deactivateButton->setVisible(mode != core::activation::LICENSE_LOCAL_FILE);
      break;

   case core::activation::LICENSE_REMOTE:
   case core::activation::LICENSE_REMOTE_AUTO:
   case core::activation::LICENSE_REMOTE_ENV:
      subtabName = QStringLiteral("serverPage");
      ui->licenseServerLineEdit->setText(desktop::activation().getLicenseManager().getLicenseServer());

      if (mode == core::activation::LICENSE_REMOTE)
      {
         ui->editServerButton->setVisible(true);
         ui->editServerButton->setEnabled(true);
         ui->clearServerButton->setVisible(true);
         ui->clearServerButton->setEnabled(true);
         ui->serverMsgLabel->setText(QString());
      }
      else if (mode == core::activation::LICENSE_REMOTE_ENV)
      {
         ui->editServerButton->setEnabled(false);
         ui->editServerButton->setVisible(false);
         ui->clearServerButton->setEnabled(false);
         ui->clearServerButton->setVisible(false);
         ui->serverMsgLabel->setText(tr("The license server was configured by your administrator and cannot be modified here."));
      }
      else if (mode == core::activation::LICENSE_REMOTE_AUTO)
      {
         ui->editServerButton->setEnabled(false);
         ui->editServerButton->setVisible(false);
         ui->clearServerButton->setEnabled(false);
         ui->clearServerButton->setVisible(false);
         ui->serverMsgLabel->setText(tr("The license server was autodetected and cannot be modified here."));
      }
      break;

   case core::activation::LICENSE_TRIAL:
      ui->trialStatusLabel->setText(
               QString::fromStdString(desktop::activation().getLicenseManager().licenseStatus()));
      subtabName = QStringLiteral("trialPage");
      break;

   default:
      LOG_ERROR_MESSAGE("Unexpected license mode");
      subtabName = QStringLiteral("trialPage");
      break;
   }
   for (int i = 0; i < ui->licenseStackedWidget->count(); i++)
   {
      if (ui->licenseStackedWidget->widget(i)->objectName() == subtabName)
      {
         ui->licenseStackedWidget->setCurrentIndex(i);
         break;
      }
   }
}

void DesktopLicenseDialogPro::currentTabChanged(int index)
{
   Q_UNUSED(index);
   QWidget* pCurrentTab = ui->licenseTypeTab->currentWidget();
   if (!pCurrentTab)
   {
      // Qt docs say this is rare but not entirely impossible, so let's be careful
      return;
   }

   licenseInvoker_.abort();

   std::string currentTabName = pCurrentTab->objectName().toStdString();
   if (currentTabName == "diagnosticsTab")
   {
      core::Error error = licenseInvoker_.runLicenseCommand(
            this,
            QStringLiteral("status"),
            QStringList(),
            tr("RStudio Pro"),
            tr("Loading license diagnostics. Please wait..."),
            [this] (const std::string& result) {
               ui->diagnosticsText->setPlainText(QString::fromStdString(result));
            },
            [this] {
               ui->diagnosticsText->setPlainText(tr("Cancelled"));
            });
      if (error)
      {
         LOG_ERROR(error);
         licenseInvoker_.abort();
      }
   }
   else
   {
      // we reload the diagnostics text every time it is shown
      ui->diagnosticsText->setPlainText(tr(""));
   }
}

void DesktopLicenseDialogPro::extendTrial()
{
   showExtendTrialDialog(this);
}

void DesktopLicenseDialogPro::activate()
{
   DesktopActivateDialogPro dialog(this);
   dialog.exec();
   if (dialog.didActivate())
   {
      close();
      desktop::activation().emitDetectLicense();
   }
}

void DesktopLicenseDialogPro::deactivate()
{
   if (showYesNoDialog(
          QMessageBox::Question,
          this,
          tr("Deactivate RStudio License Key"),
          tr("Are you sure you want to deactivate your license key?"),
          desktop::activation().getLicenseManager().getLicenseKey(),
          false))
   {
      core::Error error = desktop::activation().getLicenseManager().deactivateLicenseKey(
         this,
         [this]() { // onDeactivated
            showInfo(this, tr("Request Completed"), tr("License key was deactivated."));
            close();
            desktop::activation().emitDetectLicense();
         },
         []() { // onError
         },
         []() { // onCancel
         });
      if (error)
      {
         LOG_ERROR(error);
      }
   }
}

void DesktopLicenseDialogPro::editServer()
{
   DesktopLicenseServerDialogPro dialog(this);
   dialog.exec();
   if (dialog.didChangeServer())
   {
      close();
      desktop::activation().emitDetectLicense();
   }
}

void DesktopLicenseDialogPro::clearServer()
{
   if (showYesNoDialog(
          QMessageBox::Question,
          this,
          tr("Clear RStudio License Server"),
          tr("Are you sure you want to clear your license server setting?"),
          tr("You may need to reconfigure a license server or enter a license key to continue using RStudio Pro."),
          false))
   {
      core::Error error = desktop::activation().getLicenseManager().clearLicenseServer(
         this,
         [this]() { // onCleared
            showInfo(this, tr("Request Completed"), tr("License Server was cleared."));
            close();
            desktop::activation().emitDetectLicense();
         },
         []() { // onError
         },
         []() { // onCancel
         });
      if (error)
      {
         LOG_ERROR(error);
      }
   }

}

} // desktop
} // rstudio

