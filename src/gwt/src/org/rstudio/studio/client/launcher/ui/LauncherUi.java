/*
 * LauncherUi.java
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
package org.rstudio.studio.client.launcher.ui;

import com.google.gwt.core.client.GWT;
import com.google.gwt.dom.client.Element;
import jsinterop.annotations.JsMethod;
import jsinterop.annotations.JsOverlay;
import jsinterop.annotations.JsPackage;
import jsinterop.annotations.JsType;
import org.rstudio.core.client.ExternalJavaScriptLoader;
import org.rstudio.studio.client.launcher.model.LaunchInput;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherUiOptions;

/**
 * launcher.js wrapper
 */
@JsType(isNative= true, namespace = JsPackage.GLOBAL, name = "Object")
public class LauncherUi
{
   public native LaunchSpec getLaunchSpec();
   public native void setJobName(String name);
   public native String getJobName();

   @JsMethod(namespace = JsPackage.GLOBAL)
   public static native LauncherUi launcherUi(Element host,
                                              String rpcUrlPrefix,
                                              LaunchInput input,
                                              LauncherUiOptions options);

   @JsOverlay
   public final static void load(Runnable ready)
   {
      launcherUiLoader.addCallback(ready::run);
   }

   @JsOverlay
   private final static ExternalJavaScriptLoader launcherUiLoader =
      new ExternalJavaScriptLoader(GWT.getHostPageBaseURL() + "/launcher/js/launcher.js");
}

