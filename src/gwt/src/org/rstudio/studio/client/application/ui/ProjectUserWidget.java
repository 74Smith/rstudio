/*
 * ProjectUserWidget.java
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
package org.rstudio.studio.client.application.ui;

import org.rstudio.studio.client.projects.model.ProjectUser;

import com.google.gwt.dom.client.Style;
import com.google.gwt.dom.client.Style.FontWeight;
import com.google.gwt.dom.client.Style.TextAlign;
import com.google.gwt.dom.client.Style.Unit;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.Label;

public class ProjectUserWidget extends Composite
{
   public ProjectUserWidget(ProjectUser user)
   {
      String firstLetter = user.getUsername().toUpperCase().substring(0, 1);
      Label letter = new Label(firstLetter);
      Style letterStyle = letter.getElement().getStyle();
      letterStyle.setHeight(10, Unit.PX);
      letterStyle.setWidth(10, Unit.PX);
      letterStyle.setBackgroundColor(user.getColor());
      letterStyle.setMarginLeft(5, Unit.PX);
      letterStyle.setMarginRight(5, Unit.PX);
      letterStyle.setMarginTop(2, Unit.PX);
      letterStyle.setColor("#FFFFFF");
      letterStyle.setTextAlign(TextAlign.CENTER);
      letterStyle.setFontWeight(FontWeight.NORMAL);
      letterStyle.setFontSize(10, Unit.PX);
      letterStyle.setPadding(3, Unit.PX);
      
      // the letter J has a descender that makes it look uncentered, so adjust
      // the margins to compensate
      if (firstLetter.equals("J"))
      {
         letterStyle.setPaddingBottom(4, Unit.PX);
         letterStyle.setPaddingTop(2, Unit.PX);
      }

      letterStyle.setProperty("borderRadius", 2, Unit.PX);
      letter.setTitle(user.getUsername());
      
      initWidget(letter);
   }
}
