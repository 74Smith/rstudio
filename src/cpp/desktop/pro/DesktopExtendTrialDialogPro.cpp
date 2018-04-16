/*
 * DesktopExtendTrialDialogPro.cpp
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

#include "DesktopExtendTrialDialogPro.hpp"
#include "ui_DesktopExtendTrialDialogPro.h"

#include <QPushButton>
#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"
#include "pro/DesktopOfflineActivationDialogPro.hpp"
#include "pro/DesktopExtendOfflineTrialDialogPro.hpp"
#include "pro/DesktopExtendOfflineUnverifiedTrialDialogPro.hpp"

namespace rstudio {
namespace desktop {

ExtendTrialDialog::ExtendTrialDialog(
      QWidget *parent,
      std::function<void()> onExtended,
      std::function<void()> onError,
      std::function<void()> onCancel) :
   QDialog(parent),
   ui(new Ui::ExtendTrialDialog),
   onExtended_(onExtended),
   onError_(onError),
   onCancel_(onCancel)
{
   ui->setupUi(this);
   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);
   setWindowModality(Qt::WindowModal);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(false);
   ui->buttonBox->button(QDialogButtonBox::Ok)->setText(tr("Activate"));

   QPushButton* pOfflineExtension = new QPushButton(tr("Offline Evaluation Extension..."));
   ui->buttonBox->addButton(pOfflineExtension, QDialogButtonBox::ActionRole);
   pOfflineExtension->setAutoDefault(false);

   connect(pOfflineExtension, &QPushButton::clicked,
           this, &ExtendTrialDialog::offlineTrialExtension);

   connect(ui->extensionKeyLineEdit, &QLineEdit::textEdited,
           this, &ExtendTrialDialog::textEdited);
}

ExtendTrialDialog::~ExtendTrialDialog()
{
   delete ui;
}

void ExtendTrialDialog::accept()
{
   QString key = ui->extensionKeyLineEdit->text().trimmed();
   core::Error error = desktop::activation().getLicenseEngine().extendTrial(
         this,
         key.toUtf8().constData(),
         [this] () { // onExtended
            showInfo(this, desktop::activation().editionName(),
                     tr("%1 evaluation successfully extended.").arg(desktop::activation().editionName()),
                     QString());
            close();
            onExtended_();
         },
         [this] () { // onError
            close();
            onError_();
         },
         [this] () { // onCancel
            onCancel_();
         });
}

void ExtendTrialDialog::reject()
{
   QDialog::reject();
   onCancel_();
}

void ExtendTrialDialog::textEdited(const QString& text)
{
   Q_UNUSED(text);
   QString key = ui->extensionKeyLineEdit->text().trimmed();
   bool haveText = key.length() > 0;
   ui->buttonBox->button(QDialogButtonBox::Ok)->setEnabled(haveText);
}

void ExtendTrialDialog::offlineTrialExtension()
{
   if (desktop::activation().getLicenseEngine().getUnverifiedTrial())
   {
      // use an offline extension key (physical machine, offline, with a previous
      // unverified trial)
      ExtendOfflineUnverifiedTrialDialog dialog(
               parentWidget(),
               [this]() { // onExtended
         showInfo(parentWidget(), desktop::activation().editionName(),
                  tr("%1 evaluation successfully "
                     "extended (offline).").arg(desktop::activation().editionName()),
                  QString());
         onExtended_();
      },
      [this]() { // onError
         onError_();
      },
      []() { // onCancel
      });
      close();
      dialog.exec();
   }
   else
   {
      // generate request for a verified offline extension key
      ExtendOfflineTrialDialog dialog(
               parentWidget(),
               [this]() { // onExtended
         showInfo(parentWidget(), desktop::activation().editionName(),
                  tr("%1 evaluation successfully "
                     "activated (offline).").arg(desktop::activation().editionName()),
                  QString());
         onExtended_();
      },
      [this]() { // onError
         onError_();
      },
      []() { // onCancel
      });
      close();
      dialog.exec();
   }
}

} // desktop
} // rstudio
