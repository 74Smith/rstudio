/*
 * ProjectSharingDialog.java
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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
package org.rstudio.studio.client.projects.ui;

import org.rstudio.core.client.widget.ModalDialog;
import org.rstudio.core.client.widget.OperationWithInput;

import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.user.client.ui.Widget;

public class ProjectSharingDialog extends ModalDialog<JsArrayString>
{
   public ProjectSharingDialog(JsArrayString initialUserList,
         JsArrayString allUserList,
         OperationWithInput<JsArrayString> onApplySettings)
   {
      super("Sharing Settings", onApplySettings);
      initialUserList_ = initialUserList;
      allUserList_ = allUserList;
      setWidth("400px");
      setOkButtonCaption("Apply");
   }

   @Override
   protected JsArrayString collectInput()
   {
      return contents_.getSharedUsers();
   }

   @Override
   protected Widget createMainWidget()
   {
      contents_ = new ProjectSharing(initialUserList_, allUserList_, this);
      return contents_;
   }
   
   ProjectSharing contents_;
   JsArrayString initialUserList_;
   JsArrayString allUserList_;
}
