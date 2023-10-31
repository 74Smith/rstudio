/*
 * DatabricksThemeCreator.java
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

import org.rstudio.core.client.BrowseCap;
import org.rstudio.core.client.dom.DomUtils;
import org.rstudio.core.client.theme.ThemeColors;
import org.rstudio.core.client.theme.ThemeFonts;

import com.google.gwt.dom.client.Style;

public class DatabricksThemeCreator {
    public static DatabricksTheme create(DatabricksUIPrefs uiPrefs) {
        DatabricksTheme theme = new DatabricksTheme();
        boolean isDarkMode = uiPrefs.pUserState_.get().theme().getGlobalValue().getIsDark();

        theme.padding = "2px";
        Double headerFontSize = uiPrefs.pUIPrefs_.get().fontSizePoints().getValue() + BrowseCap.getFontSkew() + 2.0;
        theme.headerFontSize = headerFontSize.toString() + "px";
        Double fontSize = headerFontSize + 1.0;
        theme.fontSize = fontSize.toString() + "px";
        theme.headerFontWeight = "normal";
        theme.fontFamilyBody = ThemeFonts.getProportionalFont();
        theme.iconScale = "0.75";

        theme.copyIconForeground = DomUtils.extractCssValue("ace_keyword", "color");
        theme.primaryBackground = DomUtils.extractCssValue("ace_editor", "backgroundColor");
        theme.primaryForeground = DomUtils.extractCssValue("ace_editor", "color");
        theme.black = isDarkMode ? "var(--white)" : "var(--black)";
        theme.white = isDarkMode ? "var(--black)" : "var(--white)";

        Style toolbarStyle = DomUtils.getComputedStyles(DomUtils.getElementsByClassName("rstheme_toolbarWrapper")[0]);
        theme.headerBackground = toolbarStyle.getBackgroundColor();
        theme.headerForeground = isDarkMode ? "white" : "var(--primary-fg)";
        theme.headerBorder = toolbarStyle.getBorderColor();
        theme.headerBottomBorder = "var(--header-border)";
        theme.rowBottomBorder = "var(--header-border)";

        theme.buttonBackground = "var(--primary-fg)";
        theme.buttonForeground = "var(--primary-fg)";
        theme.buttonBorder = "var(--primary-fg)";
        theme.buttonHoverBackground = isDarkMode ? "var(--header-bg)" : "var(--header-border)";
        theme.buttonHoverForeground = "var(--button-fg)";
        theme.buttonPadding = "2px";

        theme.headerButtonBackground = "var(--button-bg)";
        theme.headerButtonForeground = "var(--header-fg)";
        theme.headerButtonBorder = "var(--header-button-fg)";

        theme.buttonIconFill = "var(--button-fg)";
        theme.buttonHoverIconFill = "var(--button-icon-fill)";
        theme.headerButtonIconFill = "var(--header-button-fg)";
        theme.headerButtonHoverIconFill = "var(--header-button-icon-fill)";

        theme.summaryBackground = "var(--primary-bg)";
        theme.summaryForeground = "var(--primary-fg)";
        theme.summaryBorder = isDarkMode ? "var(--header-bg)" : "var(--header-border)";

        theme.searchInputBackground = isDarkMode ? ThemeColors.darkControlBackground : ThemeColors.lightControlBackground;
        theme.searchInputForeground = "var(--header-fg)";
        theme.searchInputBorder = isDarkMode ? ThemeColors.darkControlBorder : ThemeColors.lightControlBorder;
        theme.searchInputPlaceholderOpacity = "80%";
        theme.searchInputIconFill = "var(--header-fg)";
        theme.searchInputIconOpacity = isDarkMode ? "50%" : "30%";
        theme.searchHighlightBorder = "#8AA9DB"; // focus-visible outline color
        theme.searchInputClearForeground = "white";
        theme.searchInputClearBackground = "#AEB5B9"; // sampled background color of search input clear button
        theme.searchInputClearHoverForeground = "var(--search-input-clear-fg)";
        theme.searchInputClearHoverBackground = isDarkMode ? "var(--button-hover-bg)" : "var(--button-icon-fill)";
        theme.searchInputClearScale = "0.6";

        return theme;
    }
}
