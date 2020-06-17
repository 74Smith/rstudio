/*
 * SharedProjectPro.java
 *
 * Copyright (C) 2020 by RStudio, PBC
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
package org.rstudio.studio.client.projects;

import java.util.ArrayList;

import org.rstudio.core.client.ElementIds;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.widget.Operation;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.ApplicationQuit;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.Value;
import org.rstudio.studio.client.common.filetypes.events.OpenSourceFileEvent;
import org.rstudio.studio.client.projects.events.FollowProjectUserEvent;
import org.rstudio.studio.client.projects.events.ProjectAccessRevokedEvent;
import org.rstudio.studio.client.projects.events.ProjectUserChangedEvent;
import org.rstudio.studio.client.projects.events.SyncProjectUserCursorEvent;
import org.rstudio.studio.client.projects.model.ProjectUser;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;
import org.rstudio.studio.client.projects.ui.prefs.ProjectPreferencesDialog;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.Void;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.events.SessionInitEvent;
import org.rstudio.studio.client.workbench.events.SessionInitHandler;
import org.rstudio.studio.client.workbench.views.source.SourceWindowManager;
import org.rstudio.studio.client.workbench.views.source.editors.codebrowser.CodeBrowserEditingTarget;
import org.rstudio.studio.client.workbench.views.source.events.DocTabActivatedEvent;
import org.rstudio.studio.client.workbench.views.source.events.DocTabClosedEvent;
import org.rstudio.studio.client.workbench.views.source.events.SaveFileEvent;
import org.rstudio.studio.client.workbench.views.source.events.SaveFileHandler;
import org.rstudio.studio.client.workbench.views.source.events.CollabEditEndedEvent;
import org.rstudio.studio.client.workbench.views.source.events.DocFocusedEvent;
import org.rstudio.studio.client.workbench.views.source.model.DataItem;

import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.Scheduler;
import com.google.gwt.user.client.Timer;
import com.google.inject.Inject;
import com.google.inject.Provider;
import com.google.inject.Singleton;

@Singleton
public class SharedProjectPro extends SharedProject
                          implements ProjectUserChangedEvent.Handler,
                                     FollowProjectUserEvent.Handler,
                                     SyncProjectUserCursorEvent.Handler,
                                     SaveFileHandler,
                                     DocTabActivatedEvent.Handler,
                                     DocFocusedEvent.Handler,
                                     DocTabClosedEvent.Handler,
                                     SessionInitHandler,
                                     ProjectAccessRevokedEvent.Handler,
                                     CollabEditEndedEvent.Handler
{
   public interface Binder extends CommandBinder<Commands, SharedProjectPro> {}

   @Inject
   public SharedProjectPro(Commands commands, 
                           Binder binder,
                           EventBus events,
                           Provider<ProjectsServerOperations> pServer,
                           Provider<Projects> pProjects,
                           Provider<SourceWindowManager> pSourceManager,
                           Provider<ApplicationQuit> appQuit) {
      binder.bind(commands, this);
      pProjects_ = pProjects;
      pServer_ = pServer;
      pSourceWindowManager_ = pSourceManager;
      pAppQuit_ = appQuit;
      events_ = events;
      
      // don't do much if we're not the main source window
      if (!SourceWindowManager.isMainSourceWindow())
         return;
      
      events.addHandler(ProjectUserChangedEvent.TYPE, this);
      events.addHandler(FollowProjectUserEvent.TYPE, this);
      events.addHandler(SyncProjectUserCursorEvent.TYPE, this);
      events.addHandler(SaveFileEvent.TYPE, this);
      events.addHandler(DocTabActivatedEvent.TYPE, this);
      events.addHandler(DocFocusedEvent.TYPE, this);
      events.addHandler(DocTabClosedEvent.TYPE, this);
      events.addHandler(SessionInitEvent.TYPE, this);
      events.addHandler(ProjectAccessRevokedEvent.TYPE, this);
      events.addHandler(CollabEditEndedEvent.TYPE, this);
   }
   
   @Handler
   public void onShareProject()
   {
      pProjects_.get().showProjectOptions(ProjectPreferencesDialog.SHARING, true);
   }
   
   @Override
   public ProjectUser getFollowingUser()
   {
      return followingUser_;
   }
   
   @Override
   public ProjectUser popCursorSync(String path)
   {
      if (path == syncCursorPath_)
      {
         ProjectUser syncCursorUser = syncCursorUser_;

         syncCursorPath_ = null;
         syncCursorUser_ = null;
         
         return syncCursorUser;
      }
      return null;
   }
   
   @Override
   public void reportCollabDisconnected(String path, String id)
   {
      pServer_.get().reportCollabDisconnected(path, id, 
            new VoidServerRequestCallback());
   }

   // Event handlers  ---------------------------------------------------------
   @Override
   public void onProjectUserChanged(ProjectUserChangedEvent event)
   {
      // count how many active collaborators we have
      int collaborators = numCollaborators_;
      int delta = event.getUsers() == null ? 0 : 
         event.getUsers().length();
      if (event.getChangeType() == ProjectUserChangedEvent.JOINED)
         collaborators += delta;
      else if (event.getChangeType() == ProjectUserChangedEvent.LEFT)
         collaborators -= delta;
      else if (event.getChangeType() == ProjectUserChangedEvent.REPLACED)
         collaborators = delta;
      else if (event.getChangeType() == ProjectUserChangedEvent.CHANGED &&
               followingUser_ != null)
      {
         // if we're following a user, see if we need to sync a file open
         JsArray<ProjectUser> users = event.getUsers();
         for (int i = 0; i < users.length(); i++)
         {
            // sync if this is the user we're following but their file is
            // different than ours
            if (users.get(i).getClientId() == followingUser_.getClientId() &&
                pSourceWindowManager_.get().getCurrentDocPath() != 
                  users.get(i).getCurrentlyEditing() &&
                !StringUtil.isNullOrEmpty(users.get(i).getCurrentlyEditing()))
            {
               FileSystemItem file = FileSystemItem.createFile(
                     users.get(i).getCurrentlyEditing());
               events_.fireEvent(new OpenSourceFileEvent(file, 
                           RStudioGinjector.INSTANCE.getFileTypeRegistry()
                                                    .getTextTypeForFile(file)));
            }
         }
      }
      
      // if we had no collaborators but now we have some, start broadcasting 
      // the current file 
      if (sessionInit_ && numCollaborators_ == 0 && collaborators > 0)
      {
         syncCurrentEditingPath(true);
      }
      
      numCollaborators_ = collaborators;
   }
   
   @Override
   public void onFollowProjectUser(FollowProjectUserEvent event)
   {
      followingUser_ = event.getUser();
      
      // null user indicates we stopped following a user without initiating a 
      // follow of a different user
      pServer_.get().setFollowingUser(event.getUser() == null ? 
            "" : event.getUser().getSessionId(), 
            new VoidServerRequestCallback());
   }
   
   @Override
   public void onSyncProjectUserCursor(SyncProjectUserCursorEvent event)
   {
      syncCursorPath_ = event.getPath();
      syncCursorUser_ = event.getUser();
   }

   @Override
   public void onSaveFile(SaveFileEvent event)
   {
      // if there are collaborators, let them know we've updated the file
      if (shouldBroadcast())
      {
         syncCurrentEditingPath(true);
      }
   }

   @Override
   public void onDocFocused(DocFocusedEvent event)
   {
      syncCurrentEditingPath(event.getPath(), event.getId());
   }

   @Override
   public void onDocTabActivated(DocTabActivatedEvent event)
   {
      syncCurrentEditingPath(event.getPath(), event.getId());
   }

   @Override
   public void onDocTabClosed(DocTabClosedEvent event)
   {
      // when a tab is closed, it's likely that some other tab will be 
      // activated shortly thereafter, so delay a few ms before clearing the
      // active path
      clearActiveDocTimer_.schedule(250);
   }

   @Override
   public void onSessionInit(SessionInitEvent sie)
   {
      sessionInit_ = true;
      if (numCollaborators_ > 0)
      {
         Scheduler.get().scheduleDeferred(new Scheduler.ScheduledCommand()
         {
            @Override
            public void execute()
            {
               syncCurrentEditingPath(true);
            }
         });
      }
   }
   
   @Override
   public void onProjectAccessRevoked(ProjectAccessRevokedEvent event)
   {
      ArrayList<String> buttons = new ArrayList<>();
      buttons.add("OK");
      ArrayList<String> elementIds = new ArrayList<>();
      elementIds.add(ElementIds.DIALOG_OK_BUTTON);
      ArrayList<Operation> ops = new ArrayList<>();
      ops.add(new Operation()
      {
         @Override
         public void execute()
         {
            pAppQuit_.get().performQuit(null, false);
         }
      });
      RStudioGinjector.INSTANCE.getGlobalDisplay().showGenericDialog(
            GlobalDisplay.MSG_WARNING, 
            "Project Access Revoked", 
            "Your access to this project has been revoked, and your R " +
            "session will now be terminated.", buttons, elementIds, ops, 0);
   }


   @Override
   public void onCollabEditEnded(CollabEditEndedEvent event)
   {
      // when collaboration ends for a doc, clear the cache so we'll notify the
      // server if the user edits it again
      if (event.getPath() == currentlyEditingPath_)
      {
         currentlyEditingPath_ = "";
         currentlyEditingId_ = "";
      }
   }

   // Private methods ---------------------------------------------------------
   
   private void syncCurrentEditingPath(String path, String id)
   {
      // cancel the timer if it was running
      if (clearActiveDocTimer_.isRunning())
      {
         clearActiveDocTimer_.cancel();
      }
         
      if (shouldBroadcast())
      {
         syncEditingPath(path, id, false);
      }
   }

   private void syncCurrentEditingPath(boolean updateWriteTime)
   {
      syncEditingPath(pSourceWindowManager_.get().getCurrentDocPath(), 
            pSourceWindowManager_.get().getCurrentDocId(), updateWriteTime);
   }

   private void syncEditingPath(String path, String id, boolean updateWriteTime)
   {
      final Value<String> currentId = new Value<String>(id);
      final Value<String> currentPath = new Value<String>(path);
      
      // normalize ID values
      if (currentId.getValue() == null)
         currentId.setValue("");

      // exclude empty paths, and paths to the code browser, data viewer
      // and profiler (they don't support collab sessions)
      if (currentPath.getValue() == null ||
          currentPath.getValue().startsWith(CodeBrowserEditingTarget.PATH) ||
          currentPath.getValue().startsWith(DataItem.URI_PREFIX) ||
          currentPath.getValue().toLowerCase().endsWith(".rprof") ||
          currentPath.getValue().toLowerCase().endsWith(".rprofvis")) 
      {
         currentPath.setValue("");
      }
      
      // don't report existing file unless we've been asked to 
      if (currentId.getValue() == currentlyEditingId_ && 
          !updateWriteTime)
      {
         return;
      }
      
      // don't stack RPCs
      if (savingCurrentPath_)
         return;
      
      savingCurrentPath_ = true;
      pServer_.get().setCurrentlyEditing(currentPath.getValue(), 
            currentId.getValue(),
            new ServerRequestCallback<Void>()
      {
         @Override
         public void onResponseReceived(Void v)
         {
            currentlyEditingId_ = currentId.getValue();
            currentlyEditingPath_ = currentPath.getValue();
            savingCurrentPath_ = false;
         }

         @Override
         public void onError(ServerError error)
         {
            // nothing useful to do here--the worst that happens is that other
            // users in this project don't find out which file we're working on
            savingCurrentPath_ = false;
         }
      });
   }
   
   private Timer clearActiveDocTimer_ = new Timer()
   {
      @Override
      public void run()
      {
         if (numCollaborators_ > 0)
         {
            syncEditingPath("", pSourceWindowManager_.get().getCurrentDocId(), 
                 true);
         }
      }
   };
   
   private boolean shouldBroadcast()
   {
      return sessionInit_ && numCollaborators_ > 0;
   }
   
   private final Provider<ProjectsServerOperations> pServer_;
   private final Provider<Projects> pProjects_;
   private final Provider<SourceWindowManager> pSourceWindowManager_;
   private final Provider<ApplicationQuit> pAppQuit_;
   private final EventBus events_;

   private String currentlyEditingId_;
   private String currentlyEditingPath_;
   private boolean savingCurrentPath_ = false;
   private int numCollaborators_ = 0;
   private ProjectUser followingUser_ = null;
   private String syncCursorPath_ = null;
   private ProjectUser syncCursorUser_ = null;
   private boolean sessionInit_ = false;
}
