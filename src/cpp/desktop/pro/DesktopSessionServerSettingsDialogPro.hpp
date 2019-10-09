/*
 * DesktopSessionServerSettingsDialogPro.hpp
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

#ifndef DESKTOP_SESSION_SERVER_SETTINGS_DIALOG_PRO_HPP
#define DESKTOP_SESSION_SERVER_SETTINGS_DIALOG_PRO_HPP

#include <boost/shared_ptr.hpp>

#include <QDialog>
#include <functional>

#include "DesktopSessionServersOverlay.hpp"

namespace Ui {
class SessionServerSettingsDialog;
}

namespace rstudio {

namespace core {
   class Error;
} // namespace core

namespace desktop {

class SessionServerSettingsDialog : public QDialog
{
   Q_OBJECT

public:
   SessionServerSettingsDialog(QWidget* parent = nullptr);
   ~SessionServerSettingsDialog() override;

public Q_SLOTS:
   void accept() override;
   void reject() override;

private:
   void addServer();
   void modifyServer();
   void removeServer();
   void setDefaultServer();
   void testServer();
   void serverSelectionChanged(int index);
   void updateDefaultServer(const boost::shared_ptr<SessionServer>& pNewDefault);
   void updateItemLabel(const boost::shared_ptr<SessionServer>& pItem);

   void loadSettings();

   QString labelFromServerItem(const boost::shared_ptr<SessionServer>& pItem);
   void insertServerItem(const boost::shared_ptr<SessionServer>& pItem);

   void showInvalidServerError(const core::Error& error);
   void showValidServerMessage();
   bool showCancelMessage();

   Ui::SessionServerSettingsDialog *ui;
   std::vector<boost::shared_ptr<SessionServer>> servers_;
   boost::shared_ptr<SessionServer> pDefaultServer_;
   bool dirty_;
};

} // desktop
} // rstudio

#endif // DESKTOP_SESSION_SERVER_SETTINGS_DIALOG_PRO_HPP

