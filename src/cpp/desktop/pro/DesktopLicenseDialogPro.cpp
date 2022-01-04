/*
 * DesktopLicenseDialogPro.cpp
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

#include "DesktopLicenseDialogPro.hpp"

#include "ui_DesktopLicenseDialogPro.h"
#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
#include "pro/DesktopUtilsPro.hpp"

#include <QStandardPaths>

namespace rstudio {
namespace desktop {

LicenseDialog::LicenseDialog(QWidget *parent, bool showQuitButton) :
   QDialog(parent),
   ui(new Ui::LicenseDialog),
   showQuitButton_(showQuitButton)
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

   case core::activation::LICENSE_LOCAL: // i.e. system with a valid license key from older version
   case core::activation::LICENSE_TRIAL:
      ui->trialStatusLabel->setText(
               QString::fromStdString(desktop::activation().getLicenseEngine().licenseStatus()));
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
}

void LicenseDialog::selectLicenseFile()
{
   QStringList downloadLocations = QStandardPaths::standardLocations(QStandardPaths::DownloadLocation);
   QString fileName = QFileDialog::getOpenFileName(
            this, tr("Select RStudio Pro License File"),
            downloadLocations.last(),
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

void LicenseDialog::accept()
{
   QDialog::accept();
}

void LicenseDialog::reject()
{
   QDialog::reject();
}


} // desktop
} // rstudio
