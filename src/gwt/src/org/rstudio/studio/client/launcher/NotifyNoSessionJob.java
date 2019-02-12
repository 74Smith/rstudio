/*
 * NotifyNoSessionJob.java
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
package org.rstudio.studio.client.launcher;

import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.Timer;
import org.rstudio.core.client.Debug;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.launcher.model.LauncherJob;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.remote.RemoteServerPro;

import java.util.Arrays;
import java.util.List;
import java.util.function.Consumer;

public class NotifyNoSessionJob
{
   /**
    * Invokes a callback when there is no launcher job for the given session
    * @param sessionId session to check for
    * @param onNoJob invoked when there is no job found
    * @param onTimeout invoked after 30 seconds when there is still a job
    */
   public NotifyNoSessionJob(String sessionId, Command onNoJob, Command onTimeout)
   {
      retryCount_ = 0;
      timer_ = new Timer()
      {
         public void run()
         {
            hasJob(sessionId, (foundJob) -> {
               if (!foundJob)
               {
                  cancelTimer();
                  onNoJob.execute();
               }
               else
               {
                  if (++retryCount_ == 30)
                  {
                     cancelTimer();
                     onTimeout.execute();
                  }
                  else
                  {
                     timer_.schedule(1000);
                  }
               }
            }, () -> {
               // treat inability to check on jobs as a timeout
               cancelTimer();
               onTimeout.execute();
            });
         }
      };
      timer_.schedule(1000);
   }
   
   private void cancelTimer()
   {
      if (timer_ != null)
         timer_.cancel();
      timer_ = null;
   }
   
   private void hasJob(String sessionId, Consumer<Boolean> result, Command onError)
   {
      serverPro().getJobs(
            Arrays.asList("id"),
            Arrays.asList("Pending", "Running"),
            Arrays.asList(sessionId),
            new ServerRequestCallback<List<LauncherJob>>()
            {
               @Override
               public void onResponseReceived(List<LauncherJob> response)
               {
                  // If any jobs were returned, the session has an active job
                  boolean foundJob = (response != null && response.size() > 0);
                  result.accept(foundJob);
               }
   
               @Override
               public void onError(ServerError error)
               {
                  Debug.logError(error);
                  onError.execute();
               }
            });
   }
   
   private static RemoteServerPro serverPro()
   {
      return (RemoteServerPro) RStudioGinjector.INSTANCE.getServer();
   }
   
   Timer timer_;
   int retryCount_;
}
