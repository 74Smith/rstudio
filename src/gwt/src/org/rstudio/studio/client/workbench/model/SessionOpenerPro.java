/*
 * SessionOpenerPro.java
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
package org.rstudio.studio.client.workbench.model;

import com.google.gwt.core.client.JavaScriptObject;
import com.google.inject.Provider;
import com.google.inject.Singleton;
import org.rstudio.core.client.Debug;
import org.rstudio.core.client.StringUtil;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.Application;
import org.rstudio.studio.client.application.ApplicationAction;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.application.model.ActiveSession;
import org.rstudio.studio.client.application.model.ApplicationServerOperations;
import org.rstudio.studio.client.application.model.RVersionSpec;
import org.rstudio.studio.client.application.model.SessionScope;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.common.Timers;
import org.rstudio.studio.client.launcher.NotifyNoSessionJob;
import org.rstudio.studio.client.launcher.model.AdaptObject;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherJob;
import org.rstudio.studio.client.launcher.ui.LauncherUi;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.server.remote.RemoteServerPro;
import org.rstudio.studio.client.workbench.ui.ResumeLauncherSessionDialog;

import javax.inject.Inject;
import java.util.Arrays;
import java.util.List;
import java.util.function.Consumer;

@Singleton
public class SessionOpenerPro extends SessionOpener
{
   @Inject
   SessionOpenerPro(Provider<Application> pApplication,
                    Provider<GlobalDisplay> pDisplay,
                    Provider<ApplicationServerOperations> pServer,
                    Provider<EventBus> pEventBus)
   {
      super(pApplication, pDisplay, pServer, pEventBus);
   }

   /**
    * Prepare to relaunch a launcher session, with potentially modified launcher
    * parameters.
    */
   private void resumeSession(String sessionId,
                              String url,
                              String user,
                              LaunchSpec launchSpec,
                              Consumer<String> sessionReady)
   {
      if (!isLauncherSession())
      {
         sessionReady.accept(url);
         return;
      }
      
      serverPro().updateSessionLaunchParams(sessionId, launchSpec, new ServerRequestCallback<Void>()
      {
         @Override
         public void onResponseReceived(Void response)
         {
            launchSession(url, user, launchSpec, false /*deleteSessionOnFailure*/, sessionReady);
         }

         @Override
         public void onError(ServerError error)
         {
            RStudioGinjector.INSTANCE.getGlobalDisplay().showErrorMessage(
                  "Resume Session",
                  "Could not update session launch settings." +
                        (StringUtil.isNullOrEmpty(error.getMessage()) ?
                              "" : "\n\n" + error.getMessage()));

         }
      });
   }
   
   /**
    * Launches a launcher session.
    * Note that the session ID must already be allocated.
    */
   private void launchSession(String url,
                              String user,
                              LaunchSpec launchSpec,
                              boolean deleteSessionOnFailure,
                              Consumer<String> sessionReady)
   {
      if (!isLauncherSession())
      {
         sessionReady.accept(url);
         return;
      }
      
      serverPro().launchSession(
         url,
         user,
         launchSpec,
         new ServerRequestCallback<Boolean>() {
            
            @Override
            public void onResponseReceived(Boolean response)
            {
               sessionReady.accept(appendLauncherParams(url));
            }
            
            @Override
            public void onError(ServerError error)
            {
               Debug.logError(error);
               pDisplay_.get().showErrorMessage(
                     "Launch Session",
                     "Unable to start session." +
                           (StringUtil.isNullOrEmpty(error.getMessage()) ?
                           "" : "\n\n" + error.getMessage()));

               if (deleteSessionOnFailure)
               {
                  SessionScope sessionScope = SessionScope.scopeFromUrl(url);
                  if (StringUtil.isNullOrEmpty(sessionScope.getSessionId()))
                     return;

                  // delete the session if it failed to launch
                  pServer_.get().deleteSessionDir(sessionScope.getSessionId(),
                                            new VoidServerRequestCallback());
               }
            }
         });
   }
   
   @Override
   public void navigateToActiveSession(ActiveSession session,
                                       Consumer<String> navigate)
   {
      // By default, we resume the session...
      String verb = "Resume";
      if (session.getRunning())
      {
         // ... but if the session thinks it's running, we're actually
         // doing a restore.
         verb = "Restore";
      }

      navigateToSession(
            session.getUrl(),
            session.getSessionId(),
            session.getLaunchParameters(),
            verb,
            navigate);
   }

   private void navigateToSession(String sessionUrl,
                                  String sessionId,
                                  JavaScriptObject launchParams,
                                  String verb,
                                  Consumer<String> navigate)
   {
      if (!isLauncherSession())
      {
         super.navigateToSession(sessionUrl, navigate);
         return;
      }
      
      // Look for pending or running jobs tagged with this session's ID.
      // We only return the ID field since we only need a count of jobs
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
                  if (response != null && response.size() > 0)
                  {
                     navigate.accept(appendLauncherParams(sessionUrl));
                     return;
                  }

                  String caption = verb + " Session";
                  String okButton = verb + " Session";
                  
                  if (launchParams != null)
                  {
                     new ResumeLauncherSessionDialog(
                           caption,
                           okButton,
                           AdaptObject.asLaunchSpec(launchParams),
                           input -> resumeSession(
                                 sessionId,
                                 sessionUrl,
                                 userIdentity(),
                                 input.getLaunchSpec(),
                                 navigate)
                     ).showModal();
                  }
                  else
                  {
                     LauncherUi.newSessionJobName("Session", jobName -> {
                        new ResumeLauncherSessionDialog(
                              caption,
                              okButton,
                              jobName,
                              input -> resumeSession(
                                    sessionId,
                                    sessionUrl,
                                    userIdentity(),
                                    input.getLaunchSpec(),
                                    navigate)
                        ).showModal();
                     });
                  }
               }
               
               @Override
               public void onError(ServerError error)
               {
                  pDisplay_.get().showErrorMessage(
                        "Resume Session",
                        "Could not determine session job state." +
                              (StringUtil.isNullOrEmpty(error.getMessage()) ?
                                    "" : "\n\n" + error.getMessage()));
               }
            });
   }
   
   @Override
   public void switchSession(String nextSessionUrl)
   {
      if (!isLauncherSession())
      {
         super.switchSession(nextSessionUrl);
         return;
      }
      
      // Switching projects from a launcher session; must wait for the current
      // launcher job to end before we load the new one.
      new NotifyNoSessionJob(currentSessionId(),
         () -> {
            launchSession(
                  nextSessionUrl, userIdentity(),
                  getLaunchSpec(),
                  true, /*deleteSessionOnFailure*/
                  url -> SessionOpenerPro.super.switchSession(url));
                  // WARNING: Don't replace previous line with a Java8 method reference;
                  // it doesn't resolve as expected and will call this method, instead!
         },
         () -> { // timeout or error
            pApplication_.get().loadUserHomePage();
         });
   }
   
   @Override
   public void navigateToNewSession(boolean isProject,
                                    String directory,
                                    RVersionSpec rVersion,
                                    JavaScriptObject launchParams,
                                    Consumer<String> navigate)
   {
      super.navigateToNewSession(
            isProject,
            directory,
            rVersion,
            launchParams,
            url -> launchSession(
                  url,
                  userIdentity(),
                  AdaptObject.asLaunchSpec(launchParams),
                  true, /* deleteSessionOnFailure */
                  navigate));
   }
   
   @Override
   public void navigateToNewSession(boolean isProject,
                                    String directory,
                                    RVersionSpec rVersion,
                                    Consumer<String> navigate)
   {
      if (!isLauncherSession())
      {
         super.navigateToNewSession(isProject, directory, rVersion, navigate);
         return;
      }

      LauncherUi.newSessionJobName("R Session", jobName -> {
         String caption = "Open Session";
         String okButton = "Open Session";
         new ResumeLauncherSessionDialog(
               caption,
               okButton,
               jobName,
               input -> navigateToNewSession(
                     isProject, directory, rVersion,
                     AdaptObject.fromJsInterop(input.getLaunchSpec()),
                     navigate)
         ).showModal();
      });
   }

   private void doGetJobConnectionStatus(final ServerRequestCallback<String> connectionStatusCallback)
   {
      pServer_.get().getJobConnectionStatus(new ServerRequestCallback<String>() {
         @Override
         public void onResponseReceived(String message)
         {
            connectionStatusCallback.onResponseReceived(message);

            if (!message.isEmpty())
            {
               if (numStatusRetries_ >= MAX_STATUS_RETRIES)
               {
                  Debug.logToConsole("Exceeded maximum retries for get_job_connection_status - giving up");
                  return;
               }
               numStatusRetries_++;

               // keep making the request to continue getting status updates
               getJobConnectionStatus(connectionStatusCallback);
            }
         }
         @Override
         public void onError(ServerError error)
         {
            connectionStatusCallback.onError(error);
         }
      });
   }

   @Override
   public void getJobConnectionStatus(final ServerRequestCallback<String> connectionStatusCallback)
   {
      if (!ApplicationAction.isLauncherSession())
         return;

      // Stop as soon as a response or error came back from client_init
      if (!serverPro().isInitInProgress())
         return;

      /*
       * Run this call with a delay for two reasons:
       *   1. On the first call, need to ensure the server has received the client_init call since
       * this api monitors the status of that operation. If they are sent at the same time, this one
       * may arrive first and set up a tricky situation on the server.
       *   2. If the get_job_connection_status gets load balanced to a different node than the client_init,
       * it returns immediately. Try again in hopes of finding the client_init on another node,
       * but not so rapidly as to cause performance problems.
       */
      Timers.singleShot(100, () ->
         {
            doGetJobConnectionStatus(connectionStatusCallback);
         }
      );
   }
   
   private static String appendLauncherParams(String url)
   {
      return ApplicationAction.addLauncherFlag(url);
   }
   
   public static boolean isLauncherSession()
   {
      assert RStudioGinjector.INSTANCE.getSession().getSessionInfo() != null : "Invoking isLauncherSession too early in startup";
            
      return RStudioGinjector.INSTANCE.getSession().getSessionInfo().getLauncherSession();
   }
   
   private static LaunchSpec getLaunchSpec()
   {
      return AdaptObject.asLaunchSpec(
            RStudioGinjector.INSTANCE.getSession().getSessionInfo().getLaunchParameters());
   }
   
   private RemoteServerPro serverPro()
   {
      return (RemoteServerPro) pServer_.get();
   }
   
   private static String userIdentity()
   {
      return RStudioGinjector.INSTANCE.getSession().getSessionInfo().getSystemUsername();
   }
   
   private static String currentSessionId()
   {
      return RStudioGinjector.INSTANCE.getSession().getSessionInfo().getSessionId();
   }

   private static final int MAX_STATUS_RETRIES = 10;
   private int numStatusRetries_ = 0;
}
