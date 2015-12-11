/*
 * FirepadNative.java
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
package org.rstudio.studio.client.workbench.views.source.editors.text.firepad;

import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.workbench.model.Session;

import com.google.gwt.core.client.JavaScriptObject;

public class FirepadNative extends JavaScriptObject 
{
   protected FirepadNative() 
   {
   }
   
   public static FirepadNative create(Firepad host, FilebaseNative filebase,
         JavaScriptObject aceJSO, String userColor)
   {
      Session session = RStudioGinjector.INSTANCE.getSession();
      return create(host, filebase, aceJSO,  
            session.getSessionInfo().getClientId(),
            userColor);
   }

   public final native void dispose() /*-{ 
      this.dispose();
   }-*/;
   
   public final native void setText(String text) /*-{
      this.setText(text);
   }-*/;
   
   public final native void onSynced(FirepadSyncedCallback callback) /*-{
      this.on('synced', function(isSynced) {
         callback.@org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FirepadSyncedCallback::onSynced(Z)(isSynced);
      });
   }-*/;

   private final native static FirepadNative create(Firepad host, 
         FilebaseNative filebase, JavaScriptObject aceJSO,
         String userId, String userColor) /*-{

      // initialize Firepad
      var obj = $wnd.Firepad.fromACE(filebase, aceJSO, 
      { 
         userId:      userId,
         userColor:   userColor, 
         defaultText: '' 
      });
      
      // run host callback when Firepad is ready
      obj.on('ready', function() 
      {
         host.@org.rstudio.studio.client.workbench.views.source.editors.text.firepad.Firepad::onReady()();
      });
      
      return obj;
   }-*/;
}
