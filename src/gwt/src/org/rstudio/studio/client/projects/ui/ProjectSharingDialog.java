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

import com.google.gwt.user.client.ui.Widget;

public class ProjectSharingDialog extends ModalDialog<Integer>
{
   public ProjectSharingDialog()
   {
      super("Sharing Settings", new OperationWithInput<Integer>()
      {
         @Override
         public void execute(Integer input)
         {
         }
      });
      
      setWidth("400px");
   }

   @Override
   protected Integer collectInput()
   {
      return null;
   }

   @Override
   protected Widget createMainWidget()
   {
      return new ProjectSharing();
   }
}
