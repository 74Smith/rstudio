/*
 * WorkbenchNewSessionPro.java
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
package org.rstudio.studio.client.workbench;

import com.google.gwt.core.client.JavaScriptObject;
import org.rstudio.core.client.Debug;
import org.rstudio.studio.client.launcher.model.AdaptObject;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.Desktop;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.SimpleRequestCallback;
import org.rstudio.studio.client.projects.ProjectOpener;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.workbench.WorkbenchNewSessionDialog.Result;
import org.rstudio.studio.client.workbench.model.WorkbenchServerOperations;
import org.rstudio.studio.client.workbench.prefs.model.GeneralPrefs;
import org.rstudio.studio.client.workbench.prefs.model.RPrefs;

import com.google.gwt.core.client.GWT;
import org.rstudio.studio.client.workbench.views.jobs.model.JobLauncherServerOperationsPro;

public class WorkbenchNewSessionPro extends WorkbenchNewSession
{
   @Override
   public void openNewSession(final GlobalDisplay globalDisplay,
                              final WorkbenchContext workbenchContext,
                              final WorkbenchServerOperations serverOperations,
                              final ProjectOpener projectOpener,
                              final ApplicationServerOperations server)
   {
      if (Desktop.isDesktop())
      {
         super.openNewSession(globalDisplay, workbenchContext, serverOperations, projectOpener, server);
         return;
      }
      
      // load ui preferences needed by the new session dialog
      serverOperations.getRPrefs(
            new SimpleRequestCallback<RPrefs>() {

               @Override
               public void onResponseReceived(RPrefs rPrefs)
               {
                  showModal(globalDisplay,
                            workbenchContext,
                            projectOpener,
                            server,
                            rPrefs.getGeneralPrefs());
                            
               }

               @Override
               public void onError(ServerError error)
               {
                  Debug.logError(error);
                  showModal(globalDisplay,
                            workbenchContext,
                            projectOpener,
                            server,
                            null);
               }           
            }); 
      
      
   }
   
   private void showModal(final GlobalDisplay globalDisplay,
                          final WorkbenchContext workbenchContext,
                          final ProjectOpener projectOpener,
                          final ApplicationServerOperations server,
                          GeneralPrefs prefs)
   {
      new WorkbenchNewSessionDialog(workbenchContext, projectOpener,
            new OperationWithInput<WorkbenchNewSessionDialog.Result>() {
               @Override
               public void execute(Result input) 
               {
                  JavaScriptObject jobLaunchSpec = AdaptObject.fromJsInterop(input.getLaunchSpec());
                  
                  server.getNewSessionUrl(
                     GWT.getHostPageBaseURL(), 
                     input.isProject(), 
                     input.getDirectory(),
                     input.getRVersion(),
                     jobLaunchSpec,
                     new ServerRequestCallback<String>() {
                        @Override
                        public void onResponseReceived(String url)
                        {
                           if (RStudioGinjector.INSTANCE.getSession().getSessionInfo().getLauncherSession())
                           {
                              ((JobLauncherServerOperationsPro)server).launchSession(
                                 url,
                                 workbenchContext.getUserIdentity(),
                                 jobLaunchSpec,
                                 new ServerRequestCallback<Boolean>() {
                                    
                                    @Override
                                    public void onResponseReceived(Boolean response)
                                    {
                                       globalDisplay.openWindow(url);
                                    }
                                    
                                    @Override
                                    public void onError(ServerError error)
                                    {
                                       Debug.logError(error);
                                       globalDisplay.showErrorMessage(
                                             "Launch Session",
                                             "Unable to start session.\n\n" + error.getMessage());
                                       
                                       // TODO (gary)
                                       // delete the session if it failed to launch?
                                       // see `delete_session_dir` in workspaces
                                    }
                                 });
                           }
                           else
                           {
                              globalDisplay.openWindow(url);
                           }
                        }
 
                        @Override
                        public void onError(ServerError error)
                        {
                           Debug.logError(error);
                           globalDisplay.showErrorMessage(
                                 "Create Session",
                                 "Could not allocate a new session.\n\n" + error.getMessage());
                        }
                     });
                }
      }, prefs).showModal();
   }
}
