/*
 * DatabricksTheme.java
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

package org.rstudio.studio.client.workbench.views.databricks.theme;

import jsinterop.annotations.JsType;

@JsType
public class DatabricksTheme {
    public String padding;
    public String fontSize;
    public String fontFamilyBody;
    public String iconScale;

    public String copyIconForeground;
    public String primaryBackground;
    public String primaryForeground;
    public String black;
    public String white;

    public String headerFontSize;
    public String headerFontWeight;
    public String headerBackground;
    public String headerForeground;
    public String headerBorder;
    public String headerBottomBorder;
    public String rowBottomBorder;

    public String buttonBackground;
    public String buttonForeground;
    public String buttonBorder;
    public String buttonHoverBackground;
    public String buttonHoverForeground;
    public String buttonPadding;

    public String headerButtonBackground;
    public String headerButtonForeground;
    public String headerButtonBorder;

    public String buttonIconFill;
    public String buttonHoverIconFill;
    public String headerButtonIconFill;
    public String headerButtonHoverIconFill;

    public String summaryBackground;
    public String summaryForeground;
    public String summaryBorder;

    public String searchInputBackground;
    public String searchInputForeground;
    public String searchInputBorder;
    public String searchInputPlaceholderOpacity;
    public String searchInputIconFill;
    public String searchInputIconOpacity;
    public String searchHighlightBorder;
    public String searchInputClearForeground;
    public String searchInputClearBackground;
    public String searchInputClearHoverForeground;
    public String searchInputClearHoverBackground;
    public String searchInputClearScale;
}
