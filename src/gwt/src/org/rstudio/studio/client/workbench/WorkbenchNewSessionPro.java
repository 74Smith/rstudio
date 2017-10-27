/*
 * WorkbenchNewSessionPro.java
 *
 * Copyright (C) 2009-12 by RStudio, Inc.
 *
 */

package org.rstudio.studio.client.workbench;

import org.rstudio.core.client.Debug;
import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.application.Desktop;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.SimpleRequestCallback;
import org.rstudio.studio.client.projects.ProjectOpener;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.workbench.WorkbenchNewSessionDialog.Result;
import org.rstudio.studio.client.workbench.model.WorkbenchServerOperations;
import org.rstudio.studio.client.workbench.prefs.model.GeneralPrefs;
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
   
   public void showModal(final GlobalDisplay globalDisplay,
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
      }, prefs).showModal();;
   }
}
