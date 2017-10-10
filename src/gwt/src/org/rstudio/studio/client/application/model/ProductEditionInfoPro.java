/*
 * ProductEditionInfoPro.java
 *
 * Copyright (C) 2009-17 by RStudio, Inc.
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

package org.rstudio.studio.client.application.model;

import org.rstudio.core.client.MessageDisplay;
import org.rstudio.core.client.widget.DialogBuilder;
import org.rstudio.studio.client.application.Desktop;
import org.rstudio.studio.client.common.dialog.DesktopDialogBuilderFactory;
import org.rstudio.studio.client.common.dialog.DialogBuilderFactory;

public class ProductEditionInfoPro extends ProductEditionInfo
{
   @Override
   public String editionName()
   {
      return "RStudio Pro";
   }
   
   @Override
   public boolean proLicense()
   {
      return true;
   }

   @Override
   public void showLicense()
   {
      if (Desktop.isDesktop())
      {
         DialogBuilderFactory dlgFactory = new DesktopDialogBuilderFactory();
         DialogBuilder builder = dlgFactory.create(
               MessageDisplay.MSG_INFO, "RStudio Pro License", "Work in progress...");
         
         builder.showModal();
      }
   }
}
