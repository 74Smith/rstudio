/*
 * DesktopProxyDialogPro.hpp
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

#ifndef DESKTOP_PROXY_DIALOG_PRO_HPP
#define DESKTOP_PROXY_DIALOG_PRO_HPP

#include <QDialog>

namespace Ui {
class ProxyDialog;
}

namespace rstudio {
namespace desktop {

class ProxyDialog : public QDialog
{
   Q_OBJECT

public:
   explicit ProxyDialog(QWidget *parent = 0);
   ~ProxyDialog();

   void accept() override;

private:
   Ui::ProxyDialog *ui;
};

} // desktop
} // rstudio

#endif // DESKTOP_PROXY_DIALOG_PRO_HPP
