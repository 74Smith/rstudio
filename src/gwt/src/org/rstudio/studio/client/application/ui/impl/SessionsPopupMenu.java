/*
 * SessionsPopupMenu.java
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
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
package org.rstudio.studio.client.application.ui.impl;

import org.rstudio.core.client.SafeHtmlUtil;
import org.rstudio.core.client.widget.ScrollableToolbarPopupMenu;
import org.rstudio.studio.client.application.model.ActiveSession;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.SimpleRequestCallback;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.safehtml.shared.SafeHtmlBuilder;
import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.Window;
import com.google.gwt.user.client.ui.MenuItem;

public class SessionsPopupMenu extends ScrollableToolbarPopupMenu
{
   public SessionsPopupMenu(ApplicationServerOperations server,
                            GlobalDisplay globalDisplay)
   {
      super();
      server_ = server;
      globalDisplay_ = globalDisplay;
   }
   
   @Override
   public void getDynamicPopupMenu(final DynamicPopupMenuCallback callback)
   {   
      // show progress menu and return. we need to do this because the
      // menu show/hide mouse handling doesn't work for dynamic pop ups
      // when the pop up callback is called asynchronously
      clearItems();
      addProgressMenu();
      callback.onPopupMenu(SessionsPopupMenu.this);
      
      // get active sessions
      server_.getActiveSessions(
        GWT.getHostPageBaseURL(),
        new SimpleRequestCallback<JsArray<ActiveSession>>() {
           @Override
           public void onResponseReceived(JsArray<ActiveSession> sessions)
           {
              // clear progress menu
              clearItems();
              
              // add a menu for each session
              // TODO: order this session first
              for (int i = 0; i<sessions.length(); i++)
                 addSessionMenu(sessions.get(i));
              
              // if there is more than one session then
              // add the open all sessions item
              if (sessions.length() > 1)
                 addOpenAllSessionsMenu(sessions);
           }
        });
   }

   
   private void addProgressMenu()
   {
      MenuItem menuItem = new MenuItem(
            createProgressHtml(), 
            true, 
            new Command()
      {
         @Override
         public void execute()
         {
         }
      });
      addItem(menuItem);
   }
   
   
   private void addSessionMenu(final ActiveSession session)
   {
      MenuItem menuItem = new MenuItem(
            createSessionHtml(session), 
            true, 
            new Command()
      {
         @Override
         public void execute()
         {
            Window.Location.replace(session.getUrl());
         }
      });
      
      addItem(menuItem);
      addSeparator();
   }
   
   private void addOpenAllSessionsMenu(final JsArray<ActiveSession> sessions)
   {
      MenuItem menuItem = new MenuItem(
            createSessionHtml(RES.openAllSessions(), "Open All Sessions"), 
            true, 
            new Command()
      {
         @Override
         public void execute()
         {
            String thisSessionUrl = GWT.getHostPageBaseURL();
            for (int i = 0; i<sessions.length(); i++)
            {
               ActiveSession session = sessions.get(i);
               if (!session.getUrl().equals(thisSessionUrl))
                  globalDisplay_.openWindow(session.getUrl());
            }
      
         }
      });
      
      addItem(menuItem);
     
   }
   
   String createSessionHtml(ActiveSession session)
   {
      ImageResource image = session.getProject() == null ?
            RES.iconFolder() : RES.iconRproject();
      return createSessionHtml(image, session.getWorkingDir());
   }
   
   String createSessionHtml(ImageResource icon, String name)
   {
      SafeHtmlBuilder sb = new SafeHtmlBuilder();
      SafeHtmlUtil.appendImage(sb, RES.styles().icon(), icon);
      
      // info sub-builder
      SafeHtmlBuilder sib = new SafeHtmlBuilder();  
      SafeHtmlUtil.appendDiv(sib, RES.styles().name(), name);
    
      SafeHtmlUtil.appendDiv(sb, RES.styles().name(), sib.toSafeHtml()); 
      appendNewWindowImage(sb);
     
      return sb.toSafeHtml().asString();
   }
   
   void appendNewWindowImage(SafeHtmlBuilder sb)
   {
      sb.append(SafeHtmlUtil.createOpenTag("img",
            "class", RES.styles().newWindow(),
            "title", "Open session in new window",
            "src", RES.openInNewWindow().getSafeUri().asString()));
      sb.appendHtmlConstant("</img>");   
   }
   
   
   String createProgressHtml()
   {
      SafeHtmlBuilder sb = new SafeHtmlBuilder();
      SafeHtmlUtil.appendSpan(sb, RES.styles().icon(), "");
      SafeHtmlBuilder msgSb = new SafeHtmlBuilder();
      SafeHtmlUtil.appendSpan(msgSb, RES.styles().progress(),
                              "Retreiving active sessions...");
      SafeHtmlUtil.appendDiv(sb, RES.styles().name(), msgSb.toSafeHtml());
      SafeHtmlUtil.appendSpan(sb, RES.styles().icon(), "");
      return sb.toSafeHtml().asString();
   }
   
   @Override
   protected int getMaxHeight()
   {
      return Window.getClientHeight() - 200;
   }
   
   interface Resources extends ClientBundle
   {
      @Source("SessionsPopupMenu.css")
      Styles styles();
      
      ImageResource iconRproject();
      ImageResource iconFolder();
      ImageResource openAllSessions();
      ImageResource openInNewWindow();
   }
   
   interface Styles extends CssResource
   {
      String icon();
      String name();
      String newWindow();
      String progress();
   }
   
   private static final Resources RES =  
                              (Resources) GWT.create(Resources.class);
   
   private ApplicationServerOperations server_;
   
   private GlobalDisplay globalDisplay_;
   
   static 
   {
      RES.styles().ensureInjected();
   }
}
