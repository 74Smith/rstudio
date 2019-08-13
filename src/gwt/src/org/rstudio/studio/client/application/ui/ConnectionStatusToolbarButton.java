/*
 * ConnectionStatusToolbarButton.java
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
package org.rstudio.studio.client.application.ui;

import com.google.gwt.core.client.GWT;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.ImageResource;
import org.rstudio.core.client.widget.ToolbarButton;

import com.google.gwt.event.dom.client.ClickEvent;
import com.google.gwt.event.dom.client.ClickHandler;
import org.rstudio.studio.client.application.Desktop;

public class ConnectionStatusToolbarButton extends ToolbarButton
{
   public ConnectionStatusToolbarButton()
   {
      super("",
            "Connected",
            RESOURCES.connectionStatus());

      addClickHandler(new ClickHandler()
      {
         @Override
         public void onClick(ClickEvent event)
         {
            if (Desktop.hasDesktopFrame())
               Desktop.getFrame().showSessionServerOptionsDialog();
         }
      });

      // set connection text
      if (Desktop.isDesktop())
      {
         setTitle("Connected locally");
      }
      else if (Desktop.isRemoteDesktop())
      {
         Desktop.getFrame().getSessionServer(sessionServer ->
         {
            setTitle("Connected to " + sessionServer.getName());
         });
      }

   }

   interface Resources extends ClientBundle
   {
      @Source("connectionStatus.png")
      ImageResource connectionStatus();
   }

   private static final Resources RESOURCES = (Resources) GWT.create(Resources.class);
}
