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

#include "DesktopSessionServersOverlay.hpp"

namespace Ui {
class SessionServerSettingsAddServerDialog;
}

namespace rstudio {

namespace core {
   class Error;
} // namespace core

namespace desktop {

class SessionServerSettingsAddServerDialog : public QDialog
{
   Q_OBJECT

public:
   SessionServerSettingsAddServerDialog(QWidget* parent,
                                        const std::vector<boost::shared_ptr<SessionServer>>& servers,
                                        const QString& serverName = QString(),
                                        const QString& serverUrl = QString(),
                                        bool allowPathMapping = false,
                                        const std::vector<SessionServerPathMapping>& pathMappings = {});
   ~SessionServerSettingsAddServerDialog() override;

   QString getServerName() const;
   QString getServerUrl() const;
   bool getAllowPathMapping() const;
   std::vector<SessionServerPathMapping> getPathMappings() const;

public Q_SLOTS:
   void accept() override;
   void reject() override;

private:
   void addPathMapping();
   void modifyPathMapping();
   void removePathMapping();
   QString labelFromMappingItem(const SessionServerPathMapping& mapping);

   void textEdited(const QString& text);
   void checkBoxToggled(bool enabled);

   void showInvalidUrlError();
   void showServerExistsError();
   bool showInvalidServerError(const core::Error& error);

   std::vector<boost::shared_ptr<SessionServer>> servers_;
   QString serverName_;
   QString serverUrl_;
   std::vector<SessionServerPathMapping> pathMappings_;
   Ui::SessionServerSettingsAddServerDialog *ui;
};

} // desktop
} // rstudio

#endif // DESKTOP_SESSION_SERVER_SETTINGS_ADD_SERVER_DIALOG_PRO_HPP

