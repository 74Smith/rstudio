/*
 * DatabricksThemeResponseParams.java
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

package org.rstudio.studio.client.workbench.views.databricks.message;

import com.google.gwt.core.client.JavaScriptObject;

public class DatabricksThemeResponseParams extends JavaScriptObject {
   protected DatabricksThemeResponseParams() {}

   public static native DatabricksThemeResponseParams create() /*-{
      return {};
   }-*/;

   // TODO: grab the theming colours from the actual theme
   public final native void setTheme() /*-{
      this.theme = {
         'header-bg': 'red',
         'header-fg': 'yellow',
         'header-border': 'green',
         'button-bg': 'blue',
         'button-fg': 'orange',
         'button-hover-bg': 'purple',
         'button-hover-fg': 'pink',
         'button-border': 'brown',
      };
   }-*/;

   public final native JavaScriptObject getTheme() /*-{
      return this.theme;
   }-*/;
}
