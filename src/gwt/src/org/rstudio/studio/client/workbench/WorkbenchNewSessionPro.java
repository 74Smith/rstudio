/*
 * WorkbenchNewSessionPro.java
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

package org.rstudio.studio.client.workbench;

import org.rstudio.core.client.widget.OperationWithInput;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.application.model.RVersionSpec;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.SimpleRequestCallback;
import org.rstudio.studio.client.workbench.WorkbenchNewSessionDialog.Result;

import com.google.gwt.core.client.GWT;

public class WorkbenchNewSessionPro extends WorkbenchNewSession
{
   @Override
   public void openNewSession(final GlobalDisplay globalDisplay,
                              final WorkbenchContext workbenchContext,
                              final ApplicationServerOperations server)
   {
      openNewSessionSilent(globalDisplay, workbenchContext, server);
   }
   
   private void openNewSessionSilent(
         final GlobalDisplay globalDisplay,
         final WorkbenchContext workbenchContext,
         final ApplicationServerOperations server)
   {
      // pass project dir or working dir
      String project = workbenchContext.getActiveProjectFile();
      boolean isProject = project != null;
      String directory = isProject ?
            workbenchContext.getActiveProjectDir().getPath() :
               workbenchContext.getCurrentWorkingDir().getPath();

      // pass R version
      RVersionSpec rVersion = null;

      server.getNewSessionUrl(
         GWT.getHostPageBaseURL(), 
         isProject, 
         directory,
         rVersion,
         new SimpleRequestCallback<String>() {
            @Override
            public void onResponseReceived(String url)
            {
               globalDisplay.openWindow(url);
            }
         });
   }
   
   
   @SuppressWarnings("unused")
   private void openNewSessionWithDialog(
                  final GlobalDisplay globalDisplay,
                  final WorkbenchContext workbenchContext,
                  final ApplicationServerOperations server)
   {
      new WorkbenchNewSessionDialog(workbenchContext,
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
}
