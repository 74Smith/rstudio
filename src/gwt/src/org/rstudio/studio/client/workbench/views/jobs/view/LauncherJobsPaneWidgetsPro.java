/*
 * LauncherJobsPaneWidgetsPro.java
 *
 * Copyright (C) 2009-19 by RStudio, PBC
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
package org.rstudio.studio.client.workbench.views.jobs.view;

import com.google.gwt.dom.client.Style.Cursor;
import com.google.gwt.event.shared.HandlerRegistration;
import com.google.gwt.user.client.ui.Widget;
import com.google.inject.Inject;
import org.rstudio.core.client.SessionServer;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.core.client.resources.ImageResource2x;
import org.rstudio.core.client.widget.SlidingLayoutPanel;
import org.rstudio.core.client.widget.Toolbar;
import org.rstudio.core.client.widget.ToolbarButton;
import org.rstudio.core.client.widget.ToolbarMenuButton;
import org.rstudio.studio.client.application.Desktop;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.events.LauncherServerEvent;
import org.rstudio.studio.client.application.events.LauncherServerHandler;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.icons.StandardIcons;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;
import org.rstudio.studio.client.workbench.views.jobs.events.JobSelectionEvent;
import org.rstudio.studio.client.workbench.views.jobs.model.Job;
import org.rstudio.studio.client.workbench.views.jobs.model.JobConstants;

import java.util.List;
import java.util.function.Consumer;

public class LauncherJobsPaneWidgetsPro extends LauncherJobsPaneWidgets
                                        implements LauncherServerHandler
{
   public interface Binder extends CommandBinder<Commands, LauncherJobsPaneWidgetsPro> {}
   
   @Inject
   public LauncherJobsPaneWidgetsPro(final Commands commands,
                                     GlobalDisplay display,
                                     Binder commandBinder,
                                     EventBus events,
                                     LauncherJobsList list,
                                     LauncherJobSortMenu sortMenu,
                                     LauncherJobServerSelectionMenu serverSelectionMenu,
                                     Session session)
   {
      commands_ = commands;
      display_ = display;
      events_ = events;
      list_ = list;
      sortMenu_ = sortMenu;
      serverSelectionMenu_ = serverSelectionMenu;
      session_ = session;

      events_.addHandler(LauncherServerEvent.TYPE, this);

      commandBinder.bind(commands, this);
      
      toolbar_ = new Toolbar("Launcher Jobs Tab");
      allJobs_ = new ToolbarButton(
            ToolbarButton.NoText,
            "Show all jobs",
            commands_.helpBack().getImageResource(), evt ->
      {
         // deselect current job
         events_.fireEvent(new JobSelectionEvent(current_,
               JobConstants.JOB_TYPE_LAUNCHER, false, true));
      });
      
      allJobs_.setTitle("View all launcher jobs");
      installMainToolbar();

      serverSelectionMenu_.addCheckedItemChangedHandler(server -> {
         reloadPane(server);
      });
   }
   
   @Override
   public Widget createMainWidget()
   {
      output_ = new JobOutputPanel();

      panel_ = new SlidingLayoutPanel(list_, output_);
      panel_.addStyleName("ace_editor_theme");

      return panel_;
   }
   
   @Override
   public void installJobToolbar()
   {
      toolbar_.removeAllWidgets();
      toolbar_.addLeftWidget(allJobs_);

      // if we're currently tracking a job:
      if (current_ != null)
      {
         // show the progress bar if the job hasn't been completed yet
         Job job = list_.getJob(current_);

         // clear previous progress
         if (progress_ != null)
            toolbar_.removeLeftWidget(progress_);
         
         // show progress
         progress_ = new JobProgress(events_);
         toolbar_.addLeftWidget(progress_);
         progress_.showJob(job);
      }
   }
   
   @Override
   public void installMainToolbar()
   {
      toolbar_.removeAllWidgets();
      toolbar_.addLeftWidget(commands_.startLauncherJob().createToolbarButton());
      toolbar_.addLeftSeparator();
      
      // Sort
      StandardIcons icons = StandardIcons.INSTANCE;
      
      sortButton_ = new ToolbarMenuButton(
            sortMenu_.getCurrentSortName(),
            ToolbarButton.NoTitle,
            new ImageResource2x(icons.more_actions2x()),
            sortMenu_);
   
      toolbar_.addLeftWidget(sortButton_);

      Consumer<SessionServer> installServerSelectToolbar = (initialServer) ->
      {
         toolbar_.addLeftSeparator();

         String sessionServerText = server_ != null ? server_.getName() : initialServer.getName();
         serverSelectionButton_ = new ToolbarMenuButton(
               "Showing jobs on " + sessionServerText,
               ToolbarButton.NoTitle,
               new ImageResource2x(icons.more_actions2x()),
               serverSelectionMenu_);

         toolbar_.addLeftWidget(serverSelectionButton_);
      };

      if (Desktop.hasDesktopFrame())
      {
         Desktop.getFrame().getSessionServers(servers -> {
            if (servers.length() > 0)
            {
               installServerSelectToolbar.accept(servers.get(0));
            }
         });
      }
      
      progress_ = null;
   }
   
   @Override
   public void removeProgressWidget()
   {
      if (progress_ != null)
      {
         toolbar_.removeLeftWidget(progress_);
         progress_ = null;
      }
   }
   
   @Override
   public String getCurrent()
   {
      return current_;
   }
   
   @Override
   public void setCurrent(String current)
   {
      current_ = current;
   }
   
   @Override
   public boolean isCurrent(String id)
   {
      return (current_ != null && id == current_);
   }
   
   @Override
   public void updateProgress(int timestamp)
   {
      if (progress_ != null)
      {
         progress_.updateElapsed(timestamp);
      }
   }

   @Override
   public void showProgress(Job job)
   {
      if (progress_ == null)
      {
         progress_ = new JobProgress(events_);
         toolbar_.addLeftWidget(progress_);
      }
      progress_.showJob(job);
   }
   
   @Override
   public void setInitialJobs(List<Job> jobs)
   {
      list_.setInitialJobs(jobs);
   }
   
   @Override
   public void addJob(Job job)
   {
      list_.addJob(job);
   }
   
   @Override
   public void insertJob(Job job)
   {
      list_.insertJob(job);
   }
   
   @Override
   public void removeJob(Job job)
   {
      list_.removeJob(job);
   }
   
   @Override
   public void updateJob(Job job)
   {
      list_.updateJob(job);
   }
   
   @Override
   public void clear()
   {
      list_.clear();
   }
   
   @Override
   public void syncElapsedTime(int timestamp)
   {
      list_.syncElapsedTime(timestamp);
   }

   @Override
   public Toolbar getToolbar()
   {
      return toolbar_;
   }
   
   @Override
   public JobOutputPanel getOutputPanel()
   {
      return output_;
   }
   
   @Override
   public SlidingLayoutPanel getPanel()
   {
      return panel_;
   }

   @Handler
   public void onSortLauncherJobsRecorded()
   {
      sortMenu_.setCurrentSort(UserPrefs.LAUNCHER_JOBS_SORT_RECORDED);
      sortButton_.setText(sortMenu_.getCurrentSortName());
      list_.resort();
   }
   
   @Handler
   public void onSortLauncherJobsState()
   {
      sortMenu_.setCurrentSort(UserPrefs.LAUNCHER_JOBS_SORT_STATE);
      sortButton_.setText(sortMenu_.getCurrentSortName());
      list_.resort();
   }

   public void onLauncherServerEvent(LauncherServerEvent event)
   {
      switch (event.eventType())
      {
         case ServerConnectSucceeded:
            setLabelText(NO_JOBS_RUNNING, false);
            switchLauncherServer();
            Desktop.getFrame().validateJobsConfig();
            break;

         case ServerConnectFailed:
            display_.showErrorMessage("Sign in failure",
                                      "Failed to sign in to " + server_.getName() +
                                         ". The server's jobs will be unavailable until signed in.");
            switchLauncherServer();
            setSignInLabel();
            break;

         case JobsDisabled:
            setLabelText(JOBS_FEATURE_UNAVAILABLE, false);
            switchLauncherServer();
            break;
      }
   }

   private void reloadPane(SessionServer server)
   {
      // connect to the remote launcher server via the desktop frame
      // which will handle initial authorization and determining if the
      // launcher is supported - we are notified of completion via a desktop hook
      Desktop.getFrame().setLauncherServer(server, isConnected -> {
         server_ = server;

         if (!isConnected)
         {
            setSignInLabel();
            updateLauncherServerDropdown();
         }
         else
         {
            Desktop.getFrame().getSessionServer(sessionServer ->
            {
               if (sessionServer.getName() == server.getName() && !session_.getSessionInfo().getLauncherJobsEnabled())
               {
                  // if we are connected to the session server and have its job pane loaded
                  // then it is possible it is not configured for running jobs, and so we
                  // should specifically mention that
                  setLabelText(JOBS_FEATURE_UNAVAILABLE, false);
               }
               else
               {
                  setLabelText(NO_JOBS_RUNNING, false);
               }

               switchLauncherServer();
               Desktop.getFrame().validateJobsConfig();
            });
         }
      });
   }

   private void setSignInLabel()
   {
      list_.reset(server_);
      setLabelText("You must sign in to " + server_.getName() + " to view its jobs", true);

      list_.signinLabel_.setClickHandler(() ->
      {
         Desktop.getFrame().connectToLauncherServer();
      });
   }

   private void setLabelText(String text, boolean isLink)
   {
      if (isLink)
      {
         list_.empty_.setVisible(false);
         list_.signinLabel_.setVisible(true);
         list_.signinLabel_.setText(text);
      }
      else
      {
         list_.empty_.setVisible(true);
         list_.signinLabel_.setVisible(false);
         list_.empty_.setText(text);
      }
   }

   private void switchLauncherServer()
   {
      // reset all internal launcher state since we are switching servers
      list_.reset(server_);
      updateLauncherServerDropdown();
   }

   private void updateLauncherServerDropdown()
   {
      // update the dropdown to indicate where we are connected to
      String serverName = StringUtil.truncate(server_.getName(), 15, "...");
      serverSelectionButton_.setText("Showing jobs on " + serverName);
   }

   private static final String JOBS_FEATURE_UNAVAILABLE = "The Jobs feature is not available for this server";
   private static final String NO_JOBS_RUNNING = "No jobs are currently running";

   // widgets
   private JobOutputPanel output_;
   private SlidingLayoutPanel panel_;
   private final Toolbar toolbar_;
   private final ToolbarButton allJobs_;
   private JobProgress progress_;
   private ToolbarMenuButton sortButton_;
   private ToolbarMenuButton serverSelectionButton_;
   
   // internal state
   private String current_;
   private SessionServer server_;
   
   // injected
   private final Commands commands_;
   private final GlobalDisplay display_;
   private final EventBus events_;
   private final LauncherJobsList list_;
   private final LauncherJobSortMenu sortMenu_;
   private final LauncherJobServerSelectionMenu serverSelectionMenu_;
   private final Session session_;
}
