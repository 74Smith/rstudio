/*
 * DesktopLicenseDialogPro.cpp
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

#include "DesktopLicenseDialogPro.hpp"

#include "ui_DesktopLicenseDialogPro.h"
#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
#include "pro/DesktopActivateDialogPro.hpp"
#include "pro/DesktopActivateTrialDialogPro.hpp"
#include "pro/DesktopExtendTrialDialogPro.hpp"
#include "pro/DesktopLicenseServerDialogPro.hpp"
#include "pro/DesktopUtilsPro.hpp"
#include "pro/DesktopProxyDialogPro.hpp"
#include "pro/DesktopOfflineDeactivationDialogPro.hpp"

#include <QStandardPaths>

namespace rstudio {
namespace desktop {

LicenseDialog::LicenseDialog(QWidget *parent, bool showQuitButton) :
   QDialog(parent),
   ui(new Ui::LicenseDialog),
   showQuitButton_(showQuitButton),
   quitApplication_(false)
{
   ui->setupUi(this);
   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);

   // Dialog emits a signal when it is done, either emitDetectLicense or
   // emitLaunchError, and we don't want the closure of the license dialog to
   // cause Qt to exit the main loop if we don't yet have a main window.
   preventAppQuitOnLastWindowClosed();

   updateDisplay();

   connect(ui->selectLicenseFileButton, &QPushButton::clicked,
           this, &LicenseDialog::selectLicenseFile);
   connect(ui->selectNewLicenseFileButton, &QPushButton::clicked,
           this, &LicenseDialog::selectLicenseFile);
   connect(ui->deleteLicenseFileButton, &QPushButton::clicked,
           this, &LicenseDialog::deleteLicenseFile);
   connect(ui->extendTrialButton, &QPushButton::clicked,
           this, &LicenseDialog::extendTrial);
   connect(ui->activateButton, &QPushButton::clicked,
           this, &LicenseDialog::activate);
   connect(ui->offlineDeactivateButton, &QPushButton::clicked,
           this, &LicenseDialog::deactivateOffline);
   connect(ui->serverButton, &QPushButton::clicked,
           this, &LicenseDialog::editServer);
   connect(ui->deactivateButton, &QPushButton::clicked,
           this, &LicenseDialog::deactivate);
   connect(ui->editServerButton, &QPushButton::clicked,
           this, &LicenseDialog::editServer);
   connect(ui->clearServerButton, &QPushButton::clicked,
           this, &LicenseDialog::clearServer);
   connect(ui->refreshLicenseButton, &QPushButton::clicked,
           this, &LicenseDialog::refreshLicenseActivation);
   connect(ui->editProxyButton, &QPushButton::clicked,
           this, &LicenseDialog::editProxy);
   connect(ui->activateTrialButton, &QPushButton::clicked,
           this, &LicenseDialog::activateTrial);
   connect(ui->retryLicenseServerButton, &QPushButton::clicked,
           [this]()
   {
      accept();
      desktop::activation().emitDetectLicense();
   });

   connect(ui->licenseTypeTab, &QTabWidget::currentChanged,
           this, &LicenseDialog::currentTabChanged);
}

LicenseDialog::~LicenseDialog()
{
   delete ui;
}

void LicenseDialog::updateDisplay()
{
   if (showQuitButton_)
   {
      QPushButton* pQuitButton = new QPushButton(tr("Quit"));
      ui->buttonBox->addButton(pQuitButton, QDialogButtonBox::RejectRole);
      ui->buttonBox->button(QDialogButtonBox::Ok)->setVisible(false);
   }

   QString subtabName;
   auto mode = desktop::activation().getLicenseEngine().getLicenseMode();
   switch (mode)
   {
   case core::activation::LICENSE_LOCAL:
      subtabName = QStringLiteral("keyPage");
      ui->licenseKeyStatusLabel->setText(
               QString::fromStdString(desktop::activation().getLicenseEngine().licenseStatus()));
      ui->licenseKeyLineEdit->setText(desktop::activation().getLicenseEngine().getLicenseKey());
      break;

   case core::activation::LICENSE_LOCAL_FILE:
      subtabName = QStringLiteral("filePage");
      ui->licenseFileKeyStatusLabel->setText(QString::fromStdString(
               desktop::activation().getLicenseEngine().currentLicenseStateMessage(true /*includeNonAlert*/)));
      ui->licenseFileLicenseeLineEdit->setText(desktop::activation().getLicenseEngine().getLicensee());

      // a file-based trial will have no license key so hide that field
      if (desktop::activation().getLicenseEngine().getLicenseKey().isEmpty())
      {
         ui->licenseFileKeysLabel->setVisible(false);
         ui->licenseFileKeyLineEdit->setVisible(false);
      }
      else
      {
         ui->licenseFileKeysLabel->setVisible(true);
         ui->licenseFileKeyLineEdit->setVisible(true);
         ui->licenseFileKeyLineEdit->setText(desktop::activation().getLicenseEngine().getLicenseKey());
      }
      break;

   case core::activation::LICENSE_REMOTE:
   case core::activation::LICENSE_REMOTE_AUTO:
   case core::activation::LICENSE_REMOTE_ENV:
      subtabName = QStringLiteral("serverPage");
      ui->licenseServerLineEdit->setText(desktop::activation().getLicenseEngine().getLicenseServer());

      // if license dialog was launched without an active lease, provide a button to retry
      // obtaining a lease, otherwise user would have to quit and restart, or make an edit
      // to the license-server value, in order to retry getting a lease
      ui->retryLicenseServerButton->setVisible(showQuitButton_);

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
               QString::fromStdString(desktop::activation().getLicenseEngine().licenseStatus()));
      ui->extendTrialButton->setVisible(!desktop::activation().getLicenseEngine().getHasNoTrial());
      ui->activateTrialButton->setVisible(desktop::activation().getLicenseEngine().getHasNoTrial());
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

   ui->proxyAdminLabel->setVisible(activation().getLicenseEngine().proxySetByAdmin());
   ui->editProxyButton->setVisible(!activation().getLicenseEngine().proxySetByAdmin());
}

void LicenseDialog::currentTabChanged(int index)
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

   if (currentTabName != "diagnosticsTab")
   {
      // we reload the diagnostics text every time it is shown
      ui->diagnosticsText->setPlainText(tr(""));
   }

   if (currentTabName == "diagnosticsTab")
   {
      auto mode = desktop::activation().getLicenseEngine().getLicenseMode();
      switch (mode)
      {
      // for floating license modes, don't use "status" command as it will acquire an
      // additional lease
      case core::activation::LICENSE_REMOTE:
      case core::activation::LICENSE_REMOTE_AUTO:
      case core::activation::LICENSE_REMOTE_ENV:
         {
            QString licenseServer =
                  QString::fromStdString(desktop::activation().getLicenseEngine().getLicenseManager().licenseServer);
            if (desktop::activation().allowProductUsage())
            {
               ui->diagnosticsText->setPlainText(tr("Floating license lease from [%1]").arg(licenseServer));
            }
            else
            {
               ui->diagnosticsText->setPlainText(tr("Unable to obtain floating license lease from [%1]")
                                                 .arg(licenseServer));
            }
         }
         break;

      default:
         {
            core::Error error = licenseInvoker_.runLicenseCommand(
               this,
               QStringLiteral("status"),
               QStringList(),
               desktop::activation().editionName(),
               tr("Loading license diagnostics."),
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
         break;
      }
   }
   else if (currentTabName == "proxyTab")
   {
      ui->proxyLineEdit->setText(QString::fromStdString(desktop::optionsPro().getLicenseProxy()));
   }
}

void LicenseDialog::extendTrial()
{
   ExtendTrialDialog dialog(
         this,
         [this](){ // onSet
            accept();
            desktop::activation().emitDetectLicense();
         },
         [this](){ // onError
            accept();
            desktop::activation().emitDetectLicense();
         },
         [](){ // onCancel
         });

   dialog.exec();
}

void LicenseDialog::activate()
{
   ActivateDialog dialog(
         this,
         [this]() { // onSet
            accept();
            desktop::activation().emitDetectLicense();
         },
         [this]() { // onError
            accept();
            desktop::activation().emitDetectLicense();
         },
         []() { // onCancel
         });

   dialog.exec();
}

void LicenseDialog::selectLicenseFile()
{
   QString fileName = QFileDialog::getOpenFileName(
            this, tr("Select RStudio Pro License File"),
            (QStandardPaths::standardLocations(QStandardPaths::DownloadLocation).last()),
            tr("License (*.lic)"));

   if (fileName.length() == 0)
      return;

   core::FilePath path(fileName.toStdString());
   core::Error error = desktop::activation().getLicenseEngine().installLicenseFile(
      this,
      path,
      [this]() { // onInstalled
         showInfo(this, tr("Request Completed"), tr("License was activated."), QString());
         accept();
         desktop::activation().emitDetectLicense();
      },
      []() { /* onError */ },
      []() { /* onCancel */ }
   );
}

void LicenseDialog::deleteLicenseFile()
{
   if (showYesNoDialog(
         QMessageBox::Question,
         this,
         tr("Remove RStudio License"),
         tr("Are you sure you want to remove your license?\n\n"
            "You may lose access to RStudio Pro."),
         tr("Only do this if instructed by product support or your system administrator."),
         false))
   {
      if (showYesNoDialog(
            QMessageBox::Question,
            this,
            tr("Remove Studio License"),
            tr("Are you sure? This cannot be undone."),
            tr("Select No to cancel."),
            false))
      {
         core::Error error = desktop::activation().getLicenseEngine().removeLicenseFile(
            this,
            [this]() { // onRemoved
               showInfo(this, tr("Request Completed"), tr("License was removed."), QString());
               accept();
               desktop::activation().emitDetectLicense();
            },
            []() { /* onError */ },
            []() { /* onCancel */ }
         );
      }
   }
}

void LicenseDialog::deactivate()
{
   if (showYesNoDialog(
          QMessageBox::Question,
          this,
          tr("Deactivate RStudio License Key"),
          tr("Are you sure you want to deactivate your license key?"),
          desktop::activation().getLicenseEngine().getLicenseKey(),
          false))
   {
      core::Error error = desktop::activation().getLicenseEngine().deactivateLicenseKey(
         this,
         [this]() { // onDeactivated
            showInfo(this, tr("Request Completed"), tr("License key was deactivated."), QString());
            accept();
            desktop::activation().emitDetectLicense();
         },
         [this]() { // onError
            accept();
            desktop::activation().emitDetectLicense();
         },
         []() { // onCancel
         });
      if (error)
      {
         LOG_ERROR(error);
      }
   }
}

void LicenseDialog::editServer()
{
   LicenseServerDialog dialog(
         this,
         [this]() { // onSet
            accept();
            desktop::activation().emitDetectLicense();
         },
         [this]() { // onError
            accept();
            desktop::activation().emitDetectLicense();
         },
         []() { // onCancel
         });

   dialog.exec();
}

void LicenseDialog::clearServer()
{
   if (showYesNoDialog(
          QMessageBox::Question,
          this,
          tr("Clear RStudio License Server"),
          tr("Are you sure you want to clear your license server setting?"),
          tr("You may need to reconfigure a license server or enter a license key to "
             "continue using %1.").arg(desktop::activation().editionName()),
          false))
   {
      core::Error error = desktop::activation().getLicenseEngine().clearLicenseServer(
         this,
         [this]() { // onCleared
            showInfo(this, tr("Request Completed"), tr("License Server was cleared."), QString());
            accept();
            desktop::activation().emitDetectLicense();
         },
         [this]() { // onError
            accept();
            desktop::activation().emitDetectLicense();
         },
         []() { // onCancel
         });
      if (error)
      {
         LOG_ERROR(error);
      }
   }
}

void LicenseDialog::accept()
{
   QDialog::accept();
}

void LicenseDialog::reject()
{
   // The quit button will fire reject() when clicked (because is has the RejectRole).
   if (showQuitButton_)
   {
      // If the user closes dialog via Quit, OR via [x] or hitting ESC (when there is a
      // quit button), then signal to caller to close the application.
      quitApplication_ = true;
   }
   QDialog::reject();
}

void LicenseDialog::refreshLicenseActivation()
{
   if (showYesNoDialog(
          QMessageBox::Question,
          this,
          tr("Refresh License"),
          tr("This will deactivate and then reactivate the existing license key. "
            "Use to refresh the expiration date of your license after renewing with RStudio."),
          tr("Are you sure you want to refresh your license?"),
          true /*yesDefault*/))
   {
      QString key = desktop::activation().getLicenseEngine().getLicenseKey().trimmed();
      if (key.length() > 0)
      {
         core::Error error = desktop::activation().getLicenseEngine().deactivateLicenseKey(
            this,
            [this, key]() { // onDeactivated
               core::Error error = desktop::activation().getLicenseEngine().activateLicenseKey(
                  this,
                  key.toUtf8().constData(),
                  [this] () { // onSet
                     showInfo(this,
                              tr("Request Completed"),
                              tr("%1 successfully reactivated.").arg(desktop::activation().editionName()),
                              QString());
                     accept();
                     desktop::activation().emitDetectLicense();
                  },
                  [this] () { // onError
                     accept();
                     desktop::activation().emitDetectLicense();
                  },
                  [] () { // onCancel
                  });
            },
            [this]() { // onError
               accept();
               desktop::activation().emitDetectLicense();
            },
            []() { // onCancel
            });
      }
   }
}

void LicenseDialog::editProxy()
{
   ProxyDialog dialog(
         this,
         [this]() { // onSet
            ui->proxyLineEdit->setText(QString::fromStdString(desktop::optionsPro().getLicenseProxy()));
            // proxy edits take effect immediately (i.e. used on next license-manager command),
            // so no need to dismiss license dialog and redetect license state
         },
         []() { // on Error
         },
         []() { // onCancel
         });

   dialog.exec();

}

void LicenseDialog::deactivateOffline()
{
   OfflineDeactivationDialog dialog(
         this,
         [this](const core::FilePath& saveFile) { // onDeactivated
            showInfo(this,
                     desktop::activation().editionName(),
                     tr("%1 deactivated offline: make sure to submit the contents of the "
                        "generated file via RStudio deactivation tool to free the license "
                        "for reuse.").arg(desktop::activation().editionName()),
                     QString::fromStdString(saveFile.absolutePathNative()));
            accept();
            desktop::activation().emitDetectLicense();
         },
         []() { // onError
         },
         []() { // onCancel
         });

   dialog.exec();
}

void LicenseDialog::activateTrial()
{
   ActivateTrialDialog dialog(
         this,
         [this]() { // onActivated
            showInfo(this, desktop::activation().editionName(),
                     tr("%1 evaluation successfully "
                        "activated (offline).").arg(desktop::activation().editionName()),
                     QString());
            accept();
            desktop::activation().emitDetectLicense();
         },
         [this]() { // onError
            accept();
            desktop::activation().emitDetectLicense();
         },
         []() { // onCancel
         });
   dialog.exec();
}

bool LicenseDialog::getQuitApplication() const
{
   return quitApplication_;
}

} // desktop
} // rstudio
