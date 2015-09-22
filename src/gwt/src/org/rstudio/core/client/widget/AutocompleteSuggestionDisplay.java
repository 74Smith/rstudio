/*
 * AutocompleteSuggestionDisplay.java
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
package org.rstudio.core.client.widget;

import com.google.gwt.user.client.ui.PopupPanel;
import com.google.gwt.user.client.ui.SuggestBox;

public class AutocompleteSuggestionDisplay
             extends SuggestBox.DefaultSuggestionDisplay
{
   public void setPopupWidth(String width)
   {
      PopupPanel panel = getPopupPanel();
      if (panel == null)
         return;
      
      panel.setWidth(width);
   }
   
   public void addPopupStyleName(String styleName)
   {
      PopupPanel panel = getPopupPanel();
      if (panel == null)
         return;
      
      panel.addStyleName(styleName);
   }
}
