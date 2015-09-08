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
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.projects.model.ProjectsServerOperations;
import org.rstudio.studio.client.projects.model.SharingConfigResult;
import org.rstudio.studio.client.projects.model.SharingResult;
import org.rstudio.studio.client.projects.ui.ProjectSharingDialog;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.Void;
import org.rstudio.studio.client.workbench.commands.Commands;

import com.google.gwt.core.client.JsArrayString;
import com.google.inject.Inject;
import com.google.inject.Singleton;

@Singleton
public class SharedProjectPro extends SharedProject
{
   public interface Binder extends CommandBinder<Commands, SharedProjectPro> {}

   @Inject
   public SharedProjectPro(Commands commands, 
                           Binder binder,
                           ProjectsServerOperations server,
                           GlobalDisplay display)
   {
      binder.bind(commands, this);
      server_ = server;
      display_ = display;
   }
   
   @Handler
   public void onShareProject()
   {
      server_.validateSharingConfig(
            new ServerRequestCallback<SharingConfigResult>()
      {
         @Override
         public void onResponseReceived(SharingConfigResult result)
         {
            if (result.configValid())
            {
               showSharingSettings();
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
   }
   
   private void setProjectSharedUsers(JsArrayString users)
   {
      server_.setProjectSharedUsers(users,
            new ServerRequestCallback<SharingResult>()
      {
         @Override
         public void onResponseReceived(SharingResult result)
         {
            JsArrayString failedPaths = result.getFailedPaths();
            if (failedPaths.length() > 0)
            {
               display_.showMessage(GlobalDisplay.MSG_WARNING, 
                     "Some files not shared", 
                     "RStudio was not able to change permissions on the " +
                     "following files:\n\n" +
                     failedPaths.join("\n"));
            }
         }

         @Override
         public void onError(ServerError error)
         {
            display_.showErrorMessage("Couldn't apply sharing", 
                  "An error occurred while RStudio was applying the sharing " +
                  "settings to your project.\n\n" + 
                  error.getMessage());
         }
      });
   }
   
   private void showSharingSettings()
   {
      server_.getAllServerUsers(new ServerRequestCallback<JsArrayString>()
      {
         @Override
         public void onResponseReceived(final JsArrayString allUsers)
         {
            server_.getProjectSharedUsers(
                  new ServerRequestCallback<JsArrayString>()
            {
               @Override
               public void onResponseReceived(JsArrayString users)
               {
                  ProjectSharingDialog dialog = new ProjectSharingDialog(users,
                        allUsers,
                        new OperationWithInput<JsArrayString>()
                        {
                           @Override
                           public void execute(JsArrayString input)
                           {
                              setProjectSharedUsers(input);
                           }
                        });
                  dialog.showModal();
               }

               @Override
               public void onError(ServerError error)
               {
                  display_.showErrorMessage("Sharing Settings",
                        "Could not retrieve this project's sharing settings. " +
                        "\n\n" + error.getMessage());
               }
            });
         }

         @Override
         public void onError(ServerError error)
         {
            display_.showErrorMessage("Sharing Settings",
                  "Could not retrieve this list of users on the server. \n\n" + 
                  error.getMessage());
         }
      });
   }
   
   private final ProjectsServerOperations server_;
   private final GlobalDisplay display_;
}
