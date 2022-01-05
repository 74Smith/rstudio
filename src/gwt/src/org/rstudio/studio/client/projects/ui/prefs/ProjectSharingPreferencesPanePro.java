/*
 * ProjectSharingPreferencesPanePro.java
 *
 * Copyright (C) 2022 by RStudio, PBC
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
package org.rstudio.studio.client.projects.ui.prefs;

import com.google.inject.Provider;
import org.rstudio.core.client.CommandWithArg;
import org.rstudio.core.client.prefs.RestartRequirement;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.projects.model.ProjectUserRole;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;
import org.rstudio.studio.client.projects.model.RProjectOptions;
import org.rstudio.studio.client.projects.model.SharingConfigResult;
import org.rstudio.studio.client.projects.model.SharingResult;
import org.rstudio.studio.client.projects.ui.ProjectSharing;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;

import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.user.client.ui.Label;
import com.google.inject.Inject;
import org.rstudio.studio.client.workbench.model.Session;

public class ProjectSharingPreferencesPanePro 
             extends ProjectSharingPreferencesPane
{

   @Inject
   public ProjectSharingPreferencesPanePro(ProjectsServerOperations server,
                                           GlobalDisplay display,
                                           Provider<Session> session)
   {
      session_ = session;
      server_ = server;
      display_ = display;
   }

   
   @Override
   protected void initialize(RProjectOptions prefs)
   {
      // do not attempt initialization if project sharing is disabled
      if (!session_.get().getSessionInfo().projectSupportsSharing())
         return;

      final String initFailedMsg = "RStudio could not retrieve project " +
             "sharing settings.";
      // consider: we could do this when the pane is shown rather than on init
      server_.getAllServerUsers(new ServerRequestCallback<JsArrayString>()
      {
         @Override
         public void onResponseReceived(final JsArrayString allUsers)
         {
            server_.getProjectSharedUsers(
                  new ServerRequestCallback<JsArray<ProjectUserRole>>()
            {
               @Override
               public void onResponseReceived(JsArray<ProjectUserRole> users)
               {
                  initialUsers_ = users;
                  contents_ = new ProjectSharing(initialUsers_, allUsers,
                        new CommandWithArg<Boolean>()
                        {
                           @Override
                           public void execute(Boolean arg)
                           {
                              setEnterDisabled(arg);
                           }
                        }, session_.get().getSessionInfo().getProjectSharingEnumerateServerUsers());
                  add(contents_);
               }

               @Override
               public void onError(ServerError error)
               {
                  add(new Label(initFailedMsg + "\n\n" + error.getUserMessage()));
               }
            });
         }

         @Override
         public void onError(ServerError error)
         {
            add(new Label(initFailedMsg + "\n\n" + error.getUserMessage()));
         }
      });
   }
   
   @Override
   public RestartRequirement onApply(RProjectOptions prefs)
   {
      RestartRequirement restartRequirement = new RestartRequirement();

      // it's possible we'll have nothing to do if the pane failed to init due
      // to RPC errors
      if (initialUsers_ == null ||
          contents_ == null ||
          contents_.getSharedUsers() == null)
      {
         return restartRequirement;
      }
      
      // do nothing if the user lists are equal
      if (!contents_.isDirty())
      {
         return restartRequirement;
      }
      
      server_.validateSharingConfig(
            new ServerRequestCallback<SharingConfigResult>()
      {
         @Override
         public void onResponseReceived(SharingConfigResult result)
         {
            if (result.configValid())
            {
               server_.setProjectSharedUsers(contents_.getSharedUsers(),
                     new ServerRequestCallback<SharingResult>()
               {
                  @Override
                  public void onResponseReceived(SharingResult result)
                  {
                     JsArrayString failedPaths = result.getFailedPaths();
                     if (result.succeeded() &&
                         failedPaths.length() > 0)
                     {
                        display_.showMessage(GlobalDisplay.MSG_WARNING, 
                              "Some files not shared", 
                              "Your project was shared successfully, but " +
                              "RStudio was not able to change permissions " +
                              "on the following files:\n\n" +
                              failedPaths.join("\n"));
                     }
                     else if (!result.succeeded())
                     {
                        display_.showErrorMessage("Project not shared", 
                              "RStudio was unable to share your project.\n\n" +
                              result.getErrorMessage());
                     }
                  }

                  @Override
                  public void onError(ServerError error)
                  {
                     display_.showErrorMessage("Couldn't apply sharing", 
                           "An error occurred while RStudio was applying the " +
                           "sharing settings to your project.\n\n" + 
                           error.getMessage());
                  }
               });
            }
            else
            {
               display_.showErrorMessage("Cannot share project", 
                     "This project cannot be shared because of the following " +
                     "issue: \n\n" + result.getErrorMessage() + "\n\n" +
                     "You may need to contact your administrator to resolve " +
                     "the issue.");
            }
         }

         @Override
         public void onError(ServerError error)
         {
            display_.showErrorMessage("Could not validate sharing config", 
                  error.getMessage());
         }
      });
      return restartRequirement;
   }
   
   private final ProjectsServerOperations server_;
   private final GlobalDisplay display_;
   private final Provider<Session> session_;
   private ProjectSharing contents_;
   private JsArray<ProjectUserRole> initialUsers_;
}
