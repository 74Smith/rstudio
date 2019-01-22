/*
 * AdaptObject.java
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
package org.rstudio.studio.client.launcher.model;

import com.google.gwt.core.client.JavaScriptObject;
import org.rstudio.core.client.js.JsObject;

/**
 * Interop between JsInterop and JSNI
 */
public class AdaptObject extends JavaScriptObject
{
   protected AdaptObject()
   {
   }

   /**
    * Creates a JavaScriptObject from a jsinterop-based (@JsType isNative) object.
    */
   public final static native AdaptObject fromJsInterop(Object obj) /*-{
      return obj;
   }-*/;

   /**
    * Get LaunchSpecs from JSNI object
    *
    * @param params launch parameters as a JsObject
    * @return LaunchSpec
    */
   public final static native LaunchSpec asLaunchSpec(JsObject params) /*-{
      return params;
   }-*/;

   /**
    * Get LauncherJob from JSNI object
    *
    * @param params launcher jobs as a JsObject
    * @return LauncherJob
    */
   public final static native LauncherJob asLauncherJob(JsObject params) /*-{
      return params;
   }-*/;
}

