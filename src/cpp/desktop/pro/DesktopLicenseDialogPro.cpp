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

namespace rstudio {
namespace desktop {

void showLicenseDialog(QWidget* pParent)
{
   DesktopLicenseDialogPro dialog(pParent);
   
   dialog.setLicenseStatus(QString::fromStdString(activation().licenseStatus()));
   dialog.exec();
}

} // desktop
} // rstudio

DesktopLicenseDialogPro::DesktopLicenseDialogPro(QWidget *parent) :
   QDialog(parent),
   ui(new Ui::DesktopLicenseDialogPro)
{
   ui->setupUi(this);
}

DesktopLicenseDialogPro::~DesktopLicenseDialogPro()
{
   delete ui;
}

void DesktopLicenseDialogPro::setLicenseStatus(const QString& status)
{
   ui->diagnosticsText->setPlainText(status);
}
