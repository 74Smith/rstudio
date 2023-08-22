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

   // TODO: missing options from posit-databricks-ui
   //   - font-family = Lucida Grande, serif
   //   - header font size = 11px (currently there is only one font-size css variable)
   //   - row font size = 12px (currently there is only one font-size css variable)

   // TODO: dark mode vs light mode
   // NOTE: Currently, the below colours are specific to this theme configuration (which is a light mode theme):
   //   - RStudio theme: Modern
   //   - Editor theme: Textmate (default)
   public final native void setTheme() /*-{
      this.theme = {
         'padding': '2px',
         'font-size': '11px',
         'icon-scale': '0.75',
         'header-bg': '#F4F8F9',
         'header-fg': '#3C474D',
         'header-border': '#D6DADC',
         'header-bottom-border': 'var(--header-border)',
         'row-bottom-border': 'var(--header-border)',
         'button-bg': '#000000',
         'button-fg': '#000000',
         'button-hover-bg': '#D6E9F8',
         'button-hover-fg': '#000000',
         'button-padding': '2px'
      };
   }-*/;

   public final native JavaScriptObject getTheme() /*-{
      return this.theme;
   }-*/;
}
