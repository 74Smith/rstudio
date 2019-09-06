/*
 * DesktopSessionServerSettingsAddPathMappingDialogPro.hpp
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

#ifndef DESKTOP_SESSION_SERVER_SETTINGS_ADD_PATH_MAPPING_DIALOG_PRO_HPP
#define DESKTOP_SESSION_SERVER_SETTINGS_ADD_PATH_MAPPING_DIALOG_PRO_HPP

#include <QDialog>
#include <functional>

#include "DesktopSessionServersOverlay.hpp"

namespace Ui {
class SessionServerSettingsAddPathMappingDialog;
}

namespace rstudio {

namespace core {
   class Error;
} // namespace core

namespace desktop {

class SessionServerSettingsAddPathMappingDialog : public QDialog
{
   Q_OBJECT

public:
   SessionServerSettingsAddPathMappingDialog(QWidget* parent,
                                             const std::vector<SessionServerPathMapping>& mappings,
                                             const QString& localPath = QString(),
                                             const QString& remotePath = QString());
   ~SessionServerSettingsAddPathMappingDialog() override;

   QString getLocalPath() const;
   QString getRemotePath() const;

public Q_SLOTS:
   void accept() override;
   void reject() override;

private:
   void showInvalidPathError();
   void showMappingExistsError();

   void browseFolder();
   void textEdited(const QString&);

   QString localPath_;
   const std::vector<SessionServerPathMapping> mappings_;
   Ui::SessionServerSettingsAddPathMappingDialog *ui;
};

} // desktop
} // rstudio

#endif // DESKTOP_SESSION_SERVER_SETTINGS_ADD_PATH_MAPPING_DIALOG_PRO_HPP

