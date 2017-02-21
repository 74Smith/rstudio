/*
 * FilebaseNative.java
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
package org.rstudio.studio.client.workbench.views.source.editors.text.firepad;

import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.user.client.Command;

public class FilebaseNative extends JavaScriptObject
{
   protected FilebaseNative()
   {
   }
   
   public final static native FilebaseNative create(String serverUrl,
                                                    Command onOpened,
                                                    Command onError) /*-{
      return new $wnd.Filebase(serverUrl, 
         $entry(function() {
           onOpened.@com.google.gwt.user.client.Command::execute()();
         }),
         $entry(function() {
           onError.@com.google.gwt.user.client.Command::execute()();
         }
         ));
   }-*/;
   
   public final native void setJSO(String path, JavaScriptObject value, 
         Command onComplete) /*-{
      this.child(path).set(value, function(result) {
         if (onComplete) {
            onComplete.@com.google.gwt.user.client.Command::execute()();
         }
      });
   }-*/;
   
   public final native void setBool(String path, boolean value, 
         Command onComplete) /*-{
      this.child(path).set(value, function(result) {
         if (onComplete) {
            onComplete.@com.google.gwt.user.client.Command::execute()();
         }
      });
   }-*/;
   
   public final native void setDouble(String path, double value, 
         Command onComplete) /*-{
      this.child(path).set(value, function(result) {
         if (onComplete) {
            onComplete.@com.google.gwt.user.client.Command::execute()();
         }
      });
   }-*/;
   
   public final native void setString(String path, String value, 
         Command onComplete) /*-{
      this.child(path).set(value, function(result) {
         if (onComplete) {
            onComplete.@com.google.gwt.user.client.Command::execute()();
         }
      });
   }-*/;

   public final native void close() /*-{
      this.close();
   }-*/;
   
   public final native JavaScriptObject on(String path, String event,
         FilebaseValueCallback onValue) /*-{
      var registration = $entry(function(result) {
         onValue.@org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseValueCallback::onValue(Lorg/rstudio/studio/client/workbench/views/source/editors/text/firepad/FilebaseSnapshot;)(result);
      });
      this.child(path).on(event, registration);
      return registration;
   }-*/;
   
   public final native void off(String path, String event, 
         JavaScriptObject registration) /*-{
      this.child(path).off(event, registration);
   }-*/;
   
   public final native JavaScriptObject once(String path, String event, 
         FilebaseValueCallback onValue) /*-{
      var registration = $entry(function(result) {
         onValue.@org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseValueCallback::onValue(Lorg/rstudio/studio/client/workbench/views/source/editors/text/firepad/FilebaseSnapshot;)(result);
      });
      this.child(path).once(event, registration);
      return registration;
   }-*/;
   
   public final native JavaScriptObject getKeysSince(String path, String key, 
       String event, FilebaseValueCallback onValue) /*-{
      var registration = $entry(function(result) {
         onValue.@org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseValueCallback::onValue(Lorg/rstudio/studio/client/workbench/views/source/editors/text/firepad/FilebaseSnapshot;)(result);
      });
      this.child(path).startAt(null,key).once(event, registration);
      return registration;
   }-*/;
   
   public final native JavaScriptObject onKeysSince(String path, String key,
      String event, FilebaseValueCallback onValue) /*-{
      var registration = $entry(function(result) {
         onValue.@org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseValueCallback::onValue(Lorg/rstudio/studio/client/workbench/views/source/editors/text/firepad/FilebaseSnapshot;)(result);
      });
      this.child(path).startAt(null,key).on(event, registration);
      return registration;
   }-*/;

   public final native JavaScriptObject setOnDisconnect(String path, 
         String value) /*-{
      this.child(path).onDisconnect().set(value);
   }-*/;

   public final native JavaScriptObject cancelDisconnectOps(String path) /*-{
      this.child(path).onDisconnect().cancel();
   }-*/;

   public final native JavaScriptObject onClosed(Command onClose) /*-{
      this.onClose($entry(function() {
         onClose.@com.google.gwt.user.client.Command::execute()();
      }));
   }-*/;
   
   public final static String CHILD_ADDED_EVENT = "child_added";
   public final static String CHILD_REMOVED_EVENT = "child_removed";
   public final static String VALUE_EVENT = "value";
   public final static String CHILD_CHANGED_EVENT = "child_changed";
}
