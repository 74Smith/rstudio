/*
 * LauncherSession.java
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
package org.rstudio.studio.client.workbench.model;

import com.google.gwt.core.client.JavaScriptObject;
import org.rstudio.core.client.Debug;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.RStudioGinjectorPro;
import org.rstudio.studio.client.launcher.model.AdaptObject;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;

public class LauncherSession
{
   /**
    * Launches a launcher job for a session.
    * Note that the session ID must already be allocated.
    */
   public static void launchSessionJob(String url,
                                       String user,
                                       LaunchSpec launchSpec,
                                       boolean deleteSessionOnFailure,
                                       Runnable sessionReady)
   {
      if (RStudioGinjector.INSTANCE.getSession().getSessionInfo().getLauncherSession())
      {
         JavaScriptObject params = AdaptObject.fromJsInterop(launchSpec);
         RStudioGinjectorPro.INSTANCE.getJobLauncherServerOperationsPro().launchSession(
            url,
            user,
            params,
            new ServerRequestCallback<Boolean>() {
               
               @Override
               public void onResponseReceived(Boolean response)
               {
                  sessionReady.run();
               }
               
               @Override
               public void onError(ServerError error)
               {
                  Debug.logError(error);
                  RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
                        "Launch Session",
                        "Unable to start session.\n\n" + error.getMessage());

                  if (deleteSessionOnFailure)
                  {
                     // TODO (gary)
                     // delete the session if it failed to launch
                     // see `delete_session_dir` in workspaces
                  }
               }
            });
      }
      else
      {
         sessionReady.run();
      }
   }
}
