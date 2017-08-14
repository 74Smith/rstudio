/*
 * WorkbenchNewSessionPro.java
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

package org.rstudio.studio.client.workbench;

import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.SimpleRequestCallback;
import org.rstudio.studio.client.projects.ProjectOpener;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.workbench.WorkbenchNewSessionDialog.Result;
import org.rstudio.studio.client.workbench.model.WorkbenchServerOperations;
import org.rstudio.studio.client.workbench.prefs.model.RPrefs;

import com.google.gwt.core.client.GWT;

public class WorkbenchNewSessionPro extends WorkbenchNewSession
{
   @Override
   public void openNewSession(final GlobalDisplay globalDisplay,
                              final WorkbenchContext workbenchContext,
                              final WorkbenchServerOperations serverOperations,
                              final ProjectOpener projectOpener,
                              final ApplicationServerOperations server)
   {
      // load ui preferences needed by the new session dialog
      serverOperations.getRPrefs(
            new SimpleRequestCallback<RPrefs>() {

               @Override
               public void onResponseReceived(RPrefs rPrefs)
               {
                  new WorkbenchNewSessionDialog(workbenchContext, projectOpener,
                        new OperationWithInput<WorkbenchNewSessionDialog.Result>() {
                          @Override
                          public void execute(Result input) 
                          {
                             server.getNewSessionUrl(
                                GWT.getHostPageBaseURL(), 
                                input.isProject(), 
                                input.getDirectory(),
                                input.getRVersion(),
                                new SimpleRequestCallback<String>() {
                                   @Override
                                   public void onResponseReceived(String url)
                                   {
                                      globalDisplay.openWindow(url);
                                   }
                                });  
                          }
                    }, rPrefs.getGeneralPrefs()).showModal();;
               }

               @Override
               public void onError(ServerError error)
               {
                  // could not get preferences, so use the no prefs override
                  new WorkbenchNewSessionDialog(workbenchContext, projectOpener,
                        new OperationWithInput<WorkbenchNewSessionDialog.Result>() {
                          @Override
                          public void execute(Result input) 
                          {
                             server.getNewSessionUrl(
                                GWT.getHostPageBaseURL(), 
                                input.isProject(), 
                                input.getDirectory(),
                                input.getRVersion(),
                                new SimpleRequestCallback<String>() {
                                   @Override
                                   public void onResponseReceived(String url)
                                   {
                                      globalDisplay.openWindow(url);
                                   }
                                });  
                          }
                    }).showModal();;
               }           
            }); 
      
      
   }
}
