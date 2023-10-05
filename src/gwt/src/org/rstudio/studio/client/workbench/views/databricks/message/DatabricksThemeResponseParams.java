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

import org.rstudio.studio.client.workbench.views.databricks.theme.DatabricksTheme;

import com.google.gwt.core.client.JavaScriptObject;

public class DatabricksThemeResponseParams extends JavaScriptObject {
   protected DatabricksThemeResponseParams() {}

   public static native DatabricksThemeResponseParams create() /*-{
      return {};
   }-*/;

   public final native void setTheme(DatabricksTheme databricksTheme) /*-{
      this.theme = {
         'padding': databricksTheme.padding,
         'font-size': databricksTheme.fontSize,
         'font-family-body': databricksTheme.fontFamilyBody,
         'icon-scale': databricksTheme.iconScale,
         'copy-icon-fg': databricksTheme.copyIconForeground,
         'primary-bg': databricksTheme.primaryBackground,
         'primary-fg': databricksTheme.primaryForeground,
         'black': databricksTheme.black,
         'white': databricksTheme.white,
         'header-font-size': databricksTheme.headerFontSize,
         'header-font-weight': databricksTheme.headerFontWeight,
         'header-bg': databricksTheme.headerBackground,
         'header-fg': databricksTheme.headerForeground,
         'header-border': databricksTheme.headerBorder,
         'header-bottom-border': databricksTheme.headerBottomBorder,
         'row-bottom-border': databricksTheme.rowBottomBorder,
         'button-bg': databricksTheme.buttonBackground,
         'button-fg': databricksTheme.buttonForeground,
         'button-border': databricksTheme.buttonBorder,
         'button-hover-bg': databricksTheme.buttonHoverBackground,
         'button-hover-fg': databricksTheme.buttonHoverForeground,
         'button-padding': databricksTheme.buttonPadding,
         'header-button-bg': databricksTheme.headerButtonBackground,
         'header-button-fg': databricksTheme.headerButtonForeground,
         'header-button-border': databricksTheme.headerButtonBorder,
         'button-icon-fill': databricksTheme.buttonIconFill,
         'button-hover-icon-fill': databricksTheme.buttonHoverIconFill,
         'header-button-icon-fill': databricksTheme.headerButtonIconFill,
         'header-button-hover-icon-fill': databricksTheme.headerButtonHoverIconFill,
         'summary-bg': databricksTheme.summaryBackground,
         'summary-fg': databricksTheme.summaryForeground,
         'summary-border': databricksTheme.summaryBorder,
         'search-input-bg': databricksTheme.searchInputBackground,
         'search-input-fg': databricksTheme.searchInputForeground,
         'search-input-border': databricksTheme.searchInputBorder,
         'search-input-placeholder-opacity': databricksTheme.searchInputPlaceholderOpacity,
         'search-input-icon-fill': databricksTheme.searchInputIconFill,
         'search-input-icon-opacity': databricksTheme.searchInputIconOpacity,
         'search-highlight-border': databricksTheme.searchHighlightBorder,
         'search-input-clear-fg': databricksTheme.searchInputClearForeground,
         'search-input-clear-bg': databricksTheme.searchInputClearBackground,
         'search-input-clear-hover-fg': databricksTheme.searchInputClearHoverForeground,
         'search-input-clear-hover-bg': databricksTheme.searchInputClearHoverBackground,
         'search-input-clear-scale': databricksTheme.searchInputClearScale
      };
   }-*/;

   public final native JavaScriptObject getTheme() /*-{
      return this.theme;
   }-*/;
}
