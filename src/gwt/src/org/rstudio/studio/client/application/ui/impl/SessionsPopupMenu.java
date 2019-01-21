/*
 * SessionsPopupMenu.java
 *
 * Copyright (C) 2009-19 by RStudio, Inc.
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

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Date;

import org.rstudio.core.client.js.JsObject;
import org.rstudio.core.client.resources.ImageResource2x;
import org.rstudio.core.client.SafeHtmlUtil;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.command.AppCommand;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.theme.res.ThemeResources;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.core.client.widget.ScrollableToolbarPopupMenu;
import org.rstudio.studio.client.application.ApplicationAction;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.events.SessionCountChangedEvent;
import org.rstudio.studio.client.application.model.ActiveSession;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.SimpleRequestCallback;
import org.rstudio.studio.client.launcher.model.AdaptObject;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.workbench.commands.Commands;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.Scheduler;
import com.google.gwt.dom.client.Element;
import com.google.gwt.event.logical.shared.SelectionEvent;
import com.google.gwt.event.logical.shared.SelectionHandler;
import com.google.gwt.i18n.client.DateTimeFormat;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.CssResource;
import com.google.gwt.resources.client.DataResource;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.safehtml.shared.SafeHtml;
import com.google.gwt.safehtml.shared.SafeHtmlBuilder;
import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.DOM;
import com.google.gwt.user.client.Event;
import com.google.gwt.user.client.Window;
import com.google.gwt.user.client.ui.MenuItem;
import org.rstudio.studio.client.workbench.ui.ResumeLauncherSessionDialog;
import org.rstudio.studio.client.workbench.views.jobs.model.JobLauncherServerOperationsPro;

public class SessionsPopupMenu extends ScrollableToolbarPopupMenu
{
   public SessionsPopupMenu(ApplicationServerOperations server,
                            JobLauncherServerOperationsPro launcherServer,
                            EventBus eventBus,
                            GlobalDisplay globalDisplay,
                            Commands commands)
   {
      super();
      server_ = server;
      launcherServer_ = launcherServer;
      eventBus_ = eventBus;
      globalDisplay_ = globalDisplay;
      commands_ = commands;
   }
   
   @Override
   public void getDynamicPopupMenu(final DynamicPopupMenuCallback callback)
   {   
      // dynamically set max height
      setMaxHeight(getMaxHeight());
      
      // show progress menu and return. we need to do this because the
      // menu show/hide mouse handling doesn't work for dynamic pop ups
      // when the pop up callback is called asynchronously
      clearItems();
      addProgressMenu();
      callback.onPopupMenu(SessionsPopupMenu.this);
      
      // set click tracking states to false
      newWindow_ = false;
      quitSession_ = false;
      
      // get active sessions
      server_.getActiveSessions(
        GWT.getHostPageBaseURL(),
        new SimpleRequestCallback<JsArray<ActiveSession>>() {
           @Override
           public void onResponseReceived(JsArray<ActiveSession> sessions)
           {       
              // clear progress menu
              clearItems();
              
              // add a menu for each session; record current session label
              String label = "";
              ArrayList<ActiveSession> displaySessions = 
                                           getSessionsForDisplay(sessions);
              for (int i = 0; i<displaySessions.size(); i++)
              {
                 addSessionMenu(displaySessions.get(i));
                 if (i < (displaySessions.size() - 1))
                    addSeparator();
                 if (isCurrentSession(displaySessions.get(i)))
                 {
                    String sessionLabel = sessions.get(i).getLabel();
                    if (!StringUtil.isNullOrEmpty(sessionLabel))
                        label = sessionLabel;
                 }
              }
              
              // if there is more than one session then
              // add the open all sessions item
              if (sessions.length() > 1)
              {
                 addSeparator();
                 addOpenAllSessionsMenu(sessions);
              }
              
              addSeparator();

              final String sessionLabel = label;
              addItem(new MenuItem(
                    AppCommand.formatMenuLabel(
                       null, "Label Current Session...", null),
                    true, // as HTML
                    new Scheduler.ScheduledCommand()
                    {
                       @Override
                       public void execute()
                       {
                          labelActiveSession(sessionLabel);
                       }
                    }));
              
              // fire the session count changed event
              eventBus_.fireEvent(
                    new SessionCountChangedEvent(sessions.length()));
           }
        });
   }

   private ArrayList<ActiveSession> getSessionsForDisplay(
                                  JsArray<ActiveSession> sessions)
   {
      // array list to return
      ArrayList<ActiveSession> displaySessions = new ArrayList<>();
      
      // return immediately if empty
      if (sessions.length() == 0)
         return displaySessions;
      
      // find the index of the active session
      int iActiveSession = 0;
      for (int i = 0; i<sessions.length(); i++)
      {
         if (isCurrentSession(sessions.get(i)))
         {
            iActiveSession = i;
            break;
         }
      }
      
      // order the active session first
      displaySessions.add(sessions.get(iActiveSession));
      
      // add the rest
      for (int i = 0; i<sessions.length(); i++)
      {
         if (i != iActiveSession)
            displaySessions.add(sessions.get(i));
      }
      
      // display only the directory name
      ArrayList<String> paths = new ArrayList<>();
      for (ActiveSession displaySession : displaySessions)
      {
         String path = FileSystemItem.getNameFromPath(
               displaySession.getDisplayName());
         if (path.equals(FileSystemItem.HOME_PATH))
         {
            path = "(Home)";
         }
         paths.add(path);
      }
      for (int i = 0; i<displaySessions.size(); i++)
         displaySessions.get(i).setDisplayName(paths.get(i));
      
      // return
      return displaySessions;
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
            if (newWindow_)
            {
               globalDisplay_.openWindow(session.getUrl());
            }
            else if (quitSession_)
            {
               if (isCurrentSession(session))
               {
                  commands_.quitSession().execute();
               }
               else
               {
                  String url = ApplicationAction.addAction(
                                 session.getUrl(), ApplicationAction.QUIT);
                  globalDisplay_.openWindow(url);
               }
            }
            else
            {
               // Look for pending or running jobs tagged with this session's ID.
               // We only return the ID field since we only need a count of jobs
               launcherServer_.getJobs(
                     Arrays.asList("id"),
                     Arrays.asList("Pending", "Running"),
                     Arrays.asList(session.getSessionId()),
                     new ServerRequestCallback<JsArray<JsObject>>() {
                        @Override
                        public void onResponseReceived(JsArray<JsObject> response)
                        {
                           // If any jobs were returned, the session has an active job
                           if (response != null && response.length() > 0)
                           {
                              // There's a job running for this session, so we can navigate
                              // there directly.
                              Window.Location.replace(session.getUrl());
                           }
                           else
                           {
                              // No job running; we will need to start a new job to resume the
                              // session. Prompt for the launch parameters for the new job.
                              
                              // By default, we resume the session...
                              String verb = "Resume";
                              if (session.getRunning())
                              {
                                 // ... but if the session thinks it's running, we're actually
                                 // doing a restore.
                                 verb = "Restore";
                              }
                              String caption = verb + " Session";
                              String okButton = verb + " Session";
                              
                              new ResumeLauncherSessionDialog(
                                    caption,
                                    okButton,
                                    AdaptObject.asLaunchSpec(session.getLaunchParameters()),
                                    new OperationWithInput<ResumeLauncherSessionDialog.State>()
                              {
                                 @Override
                                 public void execute(ResumeLauncherSessionDialog.State input)
                                 {
                                    Window.Location.replace(session.getUrl());
         
                                 }
                              }).showModal();
                           }
                        }
                        
                        @Override
                        public void onError(ServerError error)
                        {
                           globalDisplay_.showErrorMessage(
                                 "Resume Session",
                                 "Could not determine session job state." +
                                       (StringUtil.isNullOrEmpty(error.getMessage()) ?
                                             "" : "\n\n" + error.getMessage()));
                        }
                     });
            }
         }
      });
      
      addItem(menuItem);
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
      // build info html
      SafeHtmlBuilder sb = new SafeHtmlBuilder();
      sb.appendEscaped("R " + session.getRVersion());
      sb.appendHtmlConstant("<br/>");
      sb.appendEscaped(session.getWorkingDir());
      sb.appendHtmlConstant("<br/>");
      if (session.getExecuting())
      {
         SafeHtmlUtil.appendSpan(sb, 
                                 RES.styles().executingIcon(), 
                                 "");
         SafeHtmlUtil.appendSpan(sb, 
                                 RES.styles().executingCaption(), 
                                 "Executing");
      }
      else if (session.getRunning())
      {
         SafeHtmlUtil.appendSpan(sb, RES.styles().status(), "Idle");
      }
      else
      {
         String suspendedInfo = formatSessionLastUsed(session);
         if (session.getSuspendedSize() != 0)
         {
            suspendedInfo += "; " + StringUtil.formatFileSize(
                  session.getSuspendedSize());
         }
         SafeHtmlUtil.appendSpan(sb, RES.styles().status(),
            "Suspended (" + suspendedInfo + ")");
      }
     
      // icon
      ImageResource image = new ImageResource2x(ThemeResources.INSTANCE.rstudio2x());
            
      // determine if we need a session button
      SessionButton sessionButton = isCurrentSession(session) ?
                                            SessionButton.None :
                                            SessionButton.NewWindow;
       
      // create html
      return createSessionHtml(image,
                               AdaptObject.asLaunchSpec(session.getLaunchParameters()),
                               session.getDisplayName(),
                               session.getLabel(),
                               sb.toSafeHtml(),
                               sessionButton,
                               true);
   }
   
   String formatSessionLastUsed(ActiveSession session)
   {
      Double lastUsed = session.getLastUsed();
      Date lastUsedDate = new Date(lastUsed.longValue());
      return LAST_USED_FORMAT.format(lastUsedDate);
   }
   
   private static final DateTimeFormat LAST_USED_FORMAT
            = DateTimeFormat.getFormat("MMM d, h:mm a");
   
   String createSessionHtml(ImageResource icon, String name)
   {
      return createSessionHtml(icon,
                               null, // LaunchSpec
                               name, 
                               null, // label
                               null, // infoHtml
                               SessionButton.None, 
                               false);
   }
   
   private enum SessionButton
   {
      None,
      NewSession,
      NewWindow
   }
   
   String createSessionHtml(ImageResource icon,
                            LaunchSpec launchSpec,
                            String name,
                            String label,
                            SafeHtml infoHtml,
                            SessionButton sessionButton,
                            boolean hasQuit)
   {
      SafeHtmlBuilder sb = new SafeHtmlBuilder();
      SafeHtmlUtil.appendImage(sb, RES.styles().icon(), icon);
     
      // info sub-builder
      SafeHtmlBuilder sib = new SafeHtmlBuilder();
      
      if (launchSpec != null && !StringUtil.isNullOrEmpty(launchSpec.name))
      {
         sib.appendHtmlConstant("<div class=\"" + RES.styles().jobName() + "\">");
         sib.appendEscaped(launchSpec.name);
         sib.appendHtmlConstant(
               "<span class=\"" + RES.styles().clusterName()  + ")\"> &ndash; ");
         sib.appendEscaped(launchSpec.cluster);
         sib.appendHtmlConstant("</span>");
         sib.appendHtmlConstant("</div>");
      }
      
      sib.appendHtmlConstant("<div class=\"" + RES.styles().name() + "\">");
      sib.appendEscaped(name);
      if (!StringUtil.isNullOrEmpty(label))
      {
         sib.appendHtmlConstant(
               "<span class=\"" + RES.styles().label()  + ")\"> &ndash; ");
         sib.appendEscaped(label);
         sib.appendHtmlConstant("</span>");
      }
      sib.appendHtmlConstant("</div>");
      if (infoHtml != null)
         SafeHtmlUtil.appendDiv(sib, RES.styles().info(), infoHtml);
    
      SafeHtmlUtil.appendDiv(sb, RES.styles().center(), sib.toSafeHtml());
      
      if (sessionButton == SessionButton.NewWindow)
         appendNewWindowImage(sb);
      else
         appendEmptyImage(sb);
      if (hasQuit)
         appendQuitImage(sb);
      else
         appendEmptyImage(sb);
     
      return sb.toSafeHtml().asString();
   }
   
   void appendQuitImage(SafeHtmlBuilder sb)
   {
      appendImageButton(sb, 
                        QUIT_ID,
                        "Quit session", 
                        commands_.quitSession().getImageResource());
   }
   
   void appendNewWindowImage(SafeHtmlBuilder sb)
   {
      appendImageButton(sb, 
                        NEW_WINDOW_ID,
                        "Open session in new window", 
                        RES.openInNewWindow());
   }
   
   void appendEmptyImage(SafeHtmlBuilder sb)
   {
      SafeHtmlUtil.appendSpan(sb, RES.styles().noImage(), " ");
   }
   
   String getNewSessionTooltip(boolean isProject)
   {
      return "Open a new R session";
   }
   
   void appendImageButton(SafeHtmlBuilder sb, 
                          String id,
                          String title, 
                          ImageResource image)
   {
      sb.append(SafeHtmlUtil.createOpenTag("img",
            "id", id,
            "class", RES.styles().imageButton(),
            "title", title,
            "src", image.getSafeUri().asString()));
      sb.appendHtmlConstant("</img>");   
   }
   
   
   String createProgressHtml()
   {
      SafeHtmlBuilder sb = new SafeHtmlBuilder();
      SafeHtmlUtil.appendSpan(sb, RES.styles().icon(), "");
      SafeHtmlBuilder msgSb = new SafeHtmlBuilder();
      SafeHtmlUtil.appendSpan(msgSb, RES.styles().progress(),
                              "Retrieving active sessions...");
      SafeHtmlUtil.appendDiv(sb, RES.styles().name(), msgSb.toSafeHtml());
      SafeHtmlUtil.appendSpan(sb, RES.styles().icon(), "");
      return sb.toSafeHtml().asString();
   }
   
   private boolean isCurrentSession(ActiveSession session)
   {
      return session.getUrl().equals(GWT.getHostPageBaseURL());
   }
   
   @Override
   protected int getMaxHeight()
   {
      return Window.getClientHeight() - 100;
   }
   
   @Override
   protected ToolbarMenuBar createMenuBar()
   {
      final SessionsPopupMenuBar menuBar = new SessionsPopupMenuBar();
      menuBar.addSelectionHandler(new SelectionHandler<MenuItem>()
      {
         public void onSelection(SelectionEvent<MenuItem> event)
         {
            ensureSelectedIsVisible();
         }
      });
      return menuBar;
   }
   
   private void applySessionLabel(String label)
   {
      server_.setSessionLabel(label,
            new SimpleRequestCallback<>("Error Applying Label"));
   }
   
   private void labelActiveSession(String existingLabel)
   {
      globalDisplay_.promptForText("Set Session Label", 
            "New Session Label", existingLabel, new OperationWithInput<String>()
            {
               @Override
               public void execute(String label)
               {
                  applySessionLabel(label);
               }
            });
   }
   
   private class SessionsPopupMenuBar extends ScrollableToolbarMenuBar
   {
      public SessionsPopupMenuBar()
      {
         super(true);
      }
      
      @Override
      public void onBrowserEvent(Event event) {
        Element element = DOM.eventGetTarget(event);
        switch (DOM.eventGetType(event)) {
          case Event.ONCLICK: {
             if (element.getId().equals(NEW_WINDOW_ID))
                newWindow_ = true;
             else if (element.getId().equals(QUIT_ID))
                quitSession_ = true;
          }
        }
        super.onBrowserEvent(event);
      }
   }
   
   private boolean newWindow_ = false;
   private boolean quitSession_ = false;
   
   interface Resources extends ClientBundle
   {
      @Source("SessionsPopupMenu.css")
      Styles styles();
      
      ImageResource openAllSessions();
      ImageResource openInNewWindow();
      
      @Source("executing.gif")
      DataResource executing();
      @Source("executingSelected.gif")
      DataResource executingSelected();
   }
   
   interface Styles extends CssResource
   {
      String icon();
      String name();
      String label();
      String jobName();
      String clusterName();
      String info();
      String center();
      String imageButton();
      String progress();
      String noImage();
      String executingIcon();
      String executingCaption();
      String status();
   }
   
   private static final String QUIT_ID = "4b8986c4-dd00-406b-b1a0-4bfd4e7a27ba";
   private static final String NEW_WINDOW_ID = "c9c028fb-81a7-43d7-a4f6-4e072fd5ae88";
   
   private static final Resources RES =  
                              (Resources) GWT.create(Resources.class);
   
   private ApplicationServerOperations server_;
   private JobLauncherServerOperationsPro launcherServer_;
   private EventBus eventBus_;
   private Commands commands_;
   private GlobalDisplay globalDisplay_;
   
   static 
   {
      RES.styles().ensureInjected();
   }
}
