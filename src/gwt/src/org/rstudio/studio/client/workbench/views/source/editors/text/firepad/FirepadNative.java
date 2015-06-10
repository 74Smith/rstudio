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

   public static FirepadNative create(Firepad host, JavaScriptObject aceJSO, 
         String serverUrl)
   {
      Session session = RStudioGinjector.INSTANCE.getSession();
      return create(host, aceJSO, serverUrl, 
            session.getSessionInfo().getUserIdentity());
   }

   public final native void dispose() /*-{ 
      // close the connection to the server
      if (this.filebase)
         this.filebase.close();
      
      // clean up Firepad
      if (this.firepad)
         this.firepad.dispose();
   }-*/;

   private final native static FirepadNative create(Firepad host,
         JavaScriptObject aceJSO, String serverUrl, String userIdentity) /*-{

      var obj = {};
      
      // create the filebase connection
      obj.filebase = new $wnd.Filebase(serverUrl);
      
      // initialize Firepad
      obj.firepad = $wnd.Firepad.fromACE(obj.filebase, aceJSO, 
      { 
         // for now we salt the user ID so you can see 
         // your cursor when collaborating with yourself
         // (Firepad wants user IDs to be unique and at
         // this point we don't have the user ID list)
         userId: userIdentity + (Math.floor(Math.random() * 899) + 100),
         defaultText: '' 
      });
      
      // run host callback when Firepad is ready
      obj.firepad.on('ready', function() 
      {
         host.@org.rstudio.studio.client.workbench.views.source.editors.text.firepad.Firepad::onReady()();
      });
   }-*/;
}
