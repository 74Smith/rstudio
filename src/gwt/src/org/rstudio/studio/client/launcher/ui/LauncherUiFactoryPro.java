/*
 * LauncherUiFactoryPro.java
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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
import org.rstudio.core.client.ExternalJavaScriptLoader;
import org.rstudio.studio.client.launcher.model.LaunchInputPro;

/**
 * Factory to load the launcher.js UI for specifying job launcher parameters.
 */
public class LauncherUiFactoryPro
{
   public static native LauncherUiPro createLauncherUI(
         Element host, String rpcUrlPrefix, LaunchInputPro input) /*-{
      return $wnd.launcherUi(host, rpcUrlPrefix, input);
   }-*/;
   
   public final static ExternalJavaScriptLoader launcherUiLoader =
      new ExternalJavaScriptLoader(GWT.getHostPageBaseURL() + "/launcher/js/launcher.js");
}
