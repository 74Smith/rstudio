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
#include <functional>

namespace Ui {
class ProxyDialog;
}

namespace rstudio {
namespace desktop {

class ProxyDialog : public QDialog
{
   Q_OBJECT

public:
   ProxyDialog(
         QWidget *parent,
         std::function<void()> onSet,
         std::function<void()> onError,
         std::function<void()> onCancel);

   ~ProxyDialog() override;

   void accept() override;
   void reject() override;

private:
   Ui::ProxyDialog *ui;
   std::function<void()> onSet_;
   std::function<void()> onError_;
   std::function<void()> onCancel_;
};

} // desktop
} // rstudio

#endif // DESKTOP_PROXY_DIALOG_PRO_HPP
