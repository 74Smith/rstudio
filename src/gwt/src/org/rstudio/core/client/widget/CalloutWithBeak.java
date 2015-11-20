/*
 * CalloutWithBeak.java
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

import java.util.Iterator;

import com.google.gwt.core.client.GWT;
import com.google.gwt.uibinder.client.UiBinder;
import com.google.gwt.uibinder.client.UiField;
import com.google.gwt.user.client.ui.Composite;
import com.google.gwt.user.client.ui.HTMLPanel;
import com.google.gwt.user.client.ui.HasWidgets;
import com.google.gwt.user.client.ui.Widget;

public class CalloutWithBeak extends Composite implements HasWidgets
{
   private static CalloutWithBeakUiBinder uiBinder = GWT
         .create(CalloutWithBeakUiBinder.class);

   interface CalloutWithBeakUiBinder extends UiBinder<Widget, CalloutWithBeak>
   {
   }

   public CalloutWithBeak()
   {
      initWidget(uiBinder.createAndBindUi(this));
   }

   @Override
   public void add(Widget widget)
   {
      calloutBody_.add(widget);
   }

   @Override
   public void clear()
   {
      calloutBody_.clear();
   }

   @Override
   public Iterator<Widget> iterator()
   {
      return calloutBody_.iterator();
   }

   @Override
   public boolean remove(Widget widget)
   {
      return calloutBody_.remove(widget);
   }

   @UiField HTMLPanel calloutBody_;

}
