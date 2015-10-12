/*
 * SharedProjectPro.java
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
package org.rstudio.studio.client.projects;

import org.rstudio.core.client.command.CommandBinder;
import org.rstudio.core.client.command.Handler;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.projects.events.ProjectUserChangedEvent;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;
import org.rstudio.studio.client.projects.ui.prefs.ProjectPreferencesDialog;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.Void;
import org.rstudio.studio.client.workbench.commands.Commands;
import org.rstudio.studio.client.workbench.views.source.SourceWindowManager;
import org.rstudio.studio.client.workbench.views.source.editors.codebrowser.CodeBrowserEditingTarget;
import org.rstudio.studio.client.workbench.views.source.model.DataItem;

import com.google.gwt.core.client.Scheduler;
import com.google.inject.Inject;
import com.google.inject.Provider;
import com.google.inject.Singleton;

@Singleton
public class SharedProjectPro extends SharedProject
{
   public interface Binder extends CommandBinder<Commands, SharedProjectPro> {}

   @Inject
   public SharedProjectPro(Commands commands, 
                           Binder binder,
                           EventBus events,
                           Provider<ProjectsServerOperations> pServer,
                           Provider<Projects> pProjects,
                           Provider<SourceWindowManager> pSourceManager) {
      binder.bind(commands, this);
      pProjects_ = pProjects;
      pServer_ = pServer;
      pSourceWindowManager_ = pSourceManager;
      
      // don't do much if we're not the main source window
      if (!SourceWindowManager.isMainSourceWindow())
         return;
      
      events.addHandler(ProjectUserChangedEvent.TYPE, 
            new ProjectUserChangedEvent.Handler()
      {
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
            
            // if we had no collaborators but now we have some, start broad-
            // casting the current file
            if (numCollaborators_ == 0 && collaborators > 0)
            {
               // the timer automatically stops firing once all collaborators
               // have left
               monitorEditingPath();
            }
            
            numCollaborators_ = collaborators;
         }
      });
   }
   
   @Handler
   public void onShareProject()
   {
      pProjects_.get().showProjectOptions(ProjectPreferencesDialog.SHARING);
   }
   
   // Private methods ---------------------------------------------------------
   private void syncCurrentEditingPath()
   {
      final String currentPath = 
            pSourceWindowManager_.get().getCurrentDocPath();

      // make sure the path has changed
      if (currentPath == null)
         return;
      if (currentPath == currentlyEditingPath_)
         return;
      
      // exclude paths to the code browser and data viewer (they don't support
      // collab sessions)
      if (currentPath.startsWith(CodeBrowserEditingTarget.PATH) ||
          currentPath.startsWith(DataItem.URI_PREFIX)) 
         return;
      
      // don't stack RPCs
      if (savingCurrentPath_)
         return;
      
      savingCurrentPath_ = true;
      pServer_.get().setCurrentlyEditing(currentPath, 
            new ServerRequestCallback<Void>()
      {
         @Override
         public void onResponseReceived(Void v)
         {
            currentlyEditingPath_ = currentPath;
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
   
   private void monitorEditingPath()
   {
      syncCurrentEditingPath();
      Scheduler.get().scheduleFixedDelay(new Scheduler.RepeatingCommand()
      {
         @Override
         public boolean execute()
         {
            syncCurrentEditingPath();
            return numCollaborators_ > 0;
         }
      }, 500);
   }
   
   private final Provider<ProjectsServerOperations> pServer_;
   private final Provider<Projects> pProjects_;
   private final Provider<SourceWindowManager> pSourceWindowManager_;

   private String currentlyEditingPath_;
   private boolean savingCurrentPath_ = false;
   private int numCollaborators_ = 0;
}
