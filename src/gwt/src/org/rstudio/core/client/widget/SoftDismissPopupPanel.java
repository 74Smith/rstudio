/*
 * SoftDismissPopupPanel.java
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

import java.util.ArrayList;

import org.rstudio.core.client.layout.FadeOutAnimation;

import com.google.gwt.event.dom.client.MouseOutEvent;
import com.google.gwt.event.dom.client.MouseOutHandler;
import com.google.gwt.event.dom.client.MouseOverEvent;
import com.google.gwt.event.dom.client.MouseOverHandler;
import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.Timer;
import com.google.gwt.user.client.ui.PopupPanel;
import com.google.gwt.user.client.ui.Widget;

public class SoftDismissPopupPanel extends PopupPanel
{
   public SoftDismissPopupPanel(int autoDismissMs, boolean userInitiated,
         Widget parent)
   {
      super(true);
      autoDismissMs_ = autoDismissMs;
      parent_ = parent;
      userInitiated_ = userInitiated;
   }
   
   @Override
   public void show()
   {
      super.show();

      // don't auto dismiss when the mouse is inside the panel
      MouseOutHandler outHandler = new MouseOutHandler()
      {
         @Override
         public void onMouseOut(MouseOutEvent arg0)
         {
            if (timer_ != null)
               timer_.schedule(autoDismissMs_);
         }
      };
      
      MouseOverHandler overHandler = new MouseOverHandler()
      {
         @Override
         public void onMouseOver(MouseOverEvent arg0)
         {
            if (timer_ != null)
               timer_.cancel();
         }
      };
      
      // keep the popup alive as long as the mouse is in the parent widget
      // or the popup
      addDomHandler(outHandler, MouseOutEvent.getType());
      addDomHandler(overHandler, MouseOverEvent.getType());
      parent_.addDomHandler(outHandler, MouseOutEvent.getType());
      parent_.addDomHandler(overHandler, MouseOverEvent.getType());

      // auto dismiss if the specified time elapses with no mouse entry/exit
      timer_ = new Timer()
      {
         @Override
         public void run()
         {
            hide();
         }
      };
    
      // if this wasn't a user initiated panel, auto dismiss without waiting
      // for the mouse to leave
      if (!userInitiated_)
         timer_.schedule(autoDismissMs_);
   }
   
   @Override
   public void hide()
   {
      if (timer_ != null)
         timer_.cancel();
      if (animation_ != null)
         animation_.cancel();
      ArrayList<Widget> widgets = new ArrayList<Widget>();
      widgets.add(this);
      animation_ = new FadeOutAnimation(widgets, new Command()
      {
         @Override
         public void execute()
         {
            superHide();
         }
      });
      animation_.run(400);
   }
   
   @Override
   public boolean isShowing()
   {
      if (animation_ != null && animation_.isRunning())
         return false;
      return super.isShowing();
   }
   
   private void superHide()
   {
      super.hide();
   }
   
   private final int autoDismissMs_;
   private final Widget parent_;
   private final boolean userInitiated_;

   private Timer timer_;
   private FadeOutAnimation animation_;
}
