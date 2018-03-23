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

ProxyDialog::ProxyDialog(
      QWidget *parent,
      std::function<void()> onSet,
      std::function<void()> onError,
      std::function<void()> onCancel) :
   QDialog(parent),
   ui(new Ui::ProxyDialog),
   onSet_(onSet),
   onError_(onError),
   onCancel_(onCancel)
{
   ui->setupUi(this);
   setWindowIcon(QIcon(QString::fromUtf8(":/icons/RStudio.ico")));
   setWindowFlags((windowFlags() | Qt::Dialog) & ~Qt::WindowContextHelpButtonHint);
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
   onSet_();
}

void ProxyDialog::reject()
{
   QDialog::reject();
   onCancel_();
}

} // desktop
} // rstudio
