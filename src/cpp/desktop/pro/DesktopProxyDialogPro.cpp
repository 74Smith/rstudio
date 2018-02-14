/*
 * DesktopProxyDialogPro.cpp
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

#include "DesktopProxyDialogPro.hpp"
#include "ui_DesktopProxyDialogPro.h"

#include "DesktopActivationOverlay.hpp"
#include "DesktopUtils.hpp"

namespace rstudio {
namespace desktop {

ProxyDialog::ProxyDialog(QWidget *parent) :
   QDialog(parent),
   ui(new Ui::ProxyDialog)
{
   ui->setupUi(this);
   setWindowModality(Qt::WindowModal);
   ui->proxyLineEdit->setText(desktop::activation().getLicenseEngine().getProxy());
}

ProxyDialog::~ProxyDialog()
{
   delete ui;
}

void ProxyDialog::accept()
{
   QString proxy = ui->proxyLineEdit->text().trimmed();
   desktop::activation().getLicenseEngine().setProxy(proxy);
   close();
}

} // desktop
} // rstudio
