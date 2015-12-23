/*
 * FilebaseSnapshot.java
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

import org.rstudio.core.client.js.JsObject;

import com.google.gwt.core.client.JavaScriptObject;

public class FilebaseSnapshot extends JavaScriptObject
{
   protected FilebaseSnapshot()
   {
   }

   public final native boolean getBoolValue() /*-{
      return this.val();
   }-*/;
   
   public final native String getStringValue() /*-{
      return this.val();
   }-*/;
   
   public final native double getDoubleValue() /*-{
      return this.val();
   }-*/;
   
   public final native JsObject getJsObjValue() /*-{
      return this.val();
   }-*/;
   
   public final native JavaScriptObject getJSOValue() /*-{
      return this.val();
   }-*/;
   
   public final native String getKey() /*-{
      return this.key();
   }-*/;
}
