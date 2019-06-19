/*
 * DesktopSessionServerSettingsAddServerDialogPro.hpp
 *
 * Copyright (C) 2019 by RStudio, Inc.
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

#ifndef DESKTOP_SESSION_SERVER_SETTINGS_ADD_SERVER_DIALOG_PRO_HPP
#define DESKTOP_SESSION_SERVER_SETTINGS_ADD_SERVER_DIALOG_PRO_HPP

#include <QDialog>
#include <functional>

namespace Ui {
class SessionServerSettingsAddServerDialog;
}

namespace rstudio {
namespace desktop {

class SessionServerSettingsAddServerDialog : public QDialog
{
   Q_OBJECT

public:
   SessionServerSettingsAddServerDialog();

   ~SessionServerSettingsAddServerDialog() override;

public Q_SLOTS:
   void reject() override;
   void save();

private:
   Ui::SessionServerSettingsAddServerDialog *ui;
};

} // desktop
} // rstudio

#endif // DESKTOP_SESSION_SERVER_SETTINGS_ADD_SERVER_DIALOG_PRO_HPP

