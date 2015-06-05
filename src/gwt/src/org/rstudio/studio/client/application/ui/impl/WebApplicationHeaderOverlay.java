/*
 * WebApplicationHeaderOverlay.java
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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

package org.rstudio.studio.client.application.ui.impl;

import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.workbench.commands.Commands;

import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;

public class WebApplicationHeaderOverlay
{
   public interface Context
   {
      void addCommand(Widget widget);
      void addCommandSeparator();
   }
   
   public WebApplicationHeaderOverlay()
   {  
      RStudioGinjector.INSTANCE.injectMembers(this);
   }
   
   @Inject
   public void initialize(Commands commands,
                          ApplicationServerOperations server,
                          GlobalDisplay globalDisplay)
   {
      commands_ = commands;
      server_ = server;
      globalDisplay_ = globalDisplay;
   }
   
   public void addCommands(Context context)
   {
      sessionsMenu_ = new SessionsPopupMenu(server_, globalDisplay_); 
      sessionsButton_ = new ToolbarButton("Sessions", 
                                          (ImageResource)null,
                                          sessionsMenu_);
      context.addCommand(sessionsButton_);
      context.addCommand(commands_.newSession().createToolbarButton());
      context.addCommandSeparator();
   }
   
   private Commands commands_;
   
   private ApplicationServerOperations server_;
   private GlobalDisplay globalDisplay_;
   
   private ToolbarButton sessionsButton_;
   private SessionsPopupMenu sessionsMenu_;
   
}
