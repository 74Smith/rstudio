/*
 * DesktopOfflineActivationDialogPro.hpp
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

#ifndef DESKTOP_OFFLINE_ACTIVATION_DIALOG_PRO_HPP
#define DESKTOP_OFFLINE_ACTIVATION_DIALOG_PRO_HPP

#include <QDialog>

namespace Ui {
class OfflineActivationDialog;
}

namespace rstudio {
namespace desktop {

class OfflineActivationDialog : public QDialog
{
   Q_OBJECT

public:
   OfflineActivationDialog(QWidget *parent, const QString& key);
   ~OfflineActivationDialog();

public Q_SLOTS:
   void keyTextEdited(const QString& text);
   void responseTextEdited(const QString& text);
   void generate();
   void activate();

Q_SIGNALS:

private:
   Ui::OfflineActivationDialog *ui;
};

} // desktop
} // rstudio

#endif // DESKTOP_OFFLINE_ACTIVATION_DIALOG_PRO_HPP

