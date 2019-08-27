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

import org.rstudio.studio.client.application.Desktop;

public class ProductEditionInfoPro extends ProductEditionInfo
{
   @Override
   public String editionName()
   {
      return "RStudio" + (Desktop.isDesktop() ? "" : " Server") + " Pro";
   }
   
   @Override
   public boolean proLicense()
   {
      return true;
   }

   @Override
   public void showLicense()
   {
      if (Desktop.hasDesktopFrame())
      {
         Desktop.getFrame().showLicenseDialog();
      }
   }

   @Override
   public void showSessionServerOptionsDialog()
   {
      if (Desktop.hasDesktopFrame())
      {
         Desktop.getFrame().showSessionServerOptionsDialog();
      }
   }
}
