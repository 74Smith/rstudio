/*
 * LauncherJobRunSelectionEvent.java
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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
package org.rstudio.studio.client.workbench.views.jobs.events;

import com.google.gwt.event.shared.EventHandler;
import com.google.gwt.event.shared.GwtEvent;

/**
 * Sent when a file is chosen in the Job Launcher dialog
 */
public class LauncherJobScriptSelectedEvent extends GwtEvent<LauncherJobScriptSelectedEvent.Handler>
{
   public interface Handler extends EventHandler
   {
      void onLauncherJobScriptSelected(LauncherJobScriptSelectedEvent event);
   }
  
   @Override
   public Type<Handler> getAssociatedType()
   {
      return TYPE;
   }

   @Override
   protected void dispatch(Handler handler)
   {
      handler.onLauncherJobScriptSelected(this);
   }
   
   public LauncherJobScriptSelectedEvent(String scriptPath)
   {
      scriptPath_ = scriptPath;
   }
   
   public String getScriptPath()
   {
      return scriptPath_;
   }
   
   private String scriptPath_;
   
   public static final Type<Handler> TYPE = new Type<>();
}
