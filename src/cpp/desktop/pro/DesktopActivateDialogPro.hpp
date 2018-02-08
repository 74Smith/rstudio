/*
 * DesktopActivateDialogPro.hpp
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

#ifndef DESKTOP_ACTIVATE_DIALOG_PRO_HPP
#define DESKTOP_ACTIVATE_DIALOG_PRO_HPP

#include <QDialog>

namespace Ui {
class DesktopActivateDialogPro;
}

namespace rstudio {
namespace desktop {

class DesktopActivateDialogPro : public QDialog
{
   Q_OBJECT

public:
   explicit DesktopActivateDialogPro(QWidget *parent = 0);
   ~DesktopActivateDialogPro();

   bool didActivate() const;

public Q_SLOTS:
   void accept();
   void textEdited(const QString& text);
   void offlineActivation();

Q_SIGNALS:

private:
   Ui::DesktopActivateDialogPro *ui;
   bool didActivate_ = false;
};

} // desktop
} // rstudio

#endif // DESKTOP_ACTIVATE_DIALOG_PRO_HPP
