/*
 * LaunchSpecModifiedEvent.java 
 *
 * Copyright (C) 2022 by RStudio, PBC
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
package org.rstudio.studio.client.launcher.events;

import com.google.gwt.event.shared.EventHandler;
import com.google.gwt.event.shared.GwtEvent;

import org.rstudio.studio.client.launcher.model.LaunchSpec;

/**
 * Fired when the launcher environment is modified, either by loading-in
 * initially, or when the user makes a change manually
 */
public class LaunchSpecModifiedEvent extends GwtEvent<LaunchSpecModifiedEvent.Handler>
{
   public interface Handler extends EventHandler
   {
      void onLaunchSpecModified(LaunchSpecModifiedEvent event);
   }
  
   @Override
   public Type<Handler> getAssociatedType()
   {
      return TYPE;
   }

   @Override
   protected void dispatch(Handler handler)
   {
      handler.onLaunchSpecModified(this);
   }
   
   public LaunchSpecModifiedEvent(LaunchSpec spec)
   {
      launchSpec_ = spec;
   }
   
   public LaunchSpec getLaunchSpec()
   {
      return launchSpec_;
   }
   
   private LaunchSpec launchSpec_;
   
   public static final Type<Handler> TYPE = new Type<>();
}
