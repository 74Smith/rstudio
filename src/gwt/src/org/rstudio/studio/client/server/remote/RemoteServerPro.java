/*
 * RemoteServerPro.java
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
package org.rstudio.studio.client.server.remote;

import com.google.gwt.core.client.JsArray;
import com.google.gwt.json.client.JSONArray;
import com.google.gwt.json.client.JSONNull;
import com.google.gwt.json.client.JSONObject;
import com.google.gwt.json.client.JSONString;
import com.google.inject.Inject;
import com.google.inject.Provider;
import com.google.inject.Singleton;
import org.rstudio.core.client.js.JsObject;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.JSONUtils;
import org.rstudio.studio.client.common.console.ConsoleProcess;
import org.rstudio.studio.client.common.satellite.SatelliteManager;
import org.rstudio.studio.client.workbench.views.connections.model.Connection;
import org.rstudio.studio.client.workbench.views.connections.model.NewConnectionContext;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksAuthenticationState;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksRequest;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksResponse;
import org.rstudio.studio.client.workbench.views.databricks.model.DatabricksServerOperations;
import org.rstudio.studio.client.launcher.model.AdaptObject;
import org.rstudio.studio.client.launcher.model.JobContainerUser;
import org.rstudio.studio.client.launcher.model.LaunchSpec;
import org.rstudio.studio.client.launcher.model.LauncherJob;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.views.jobs.model.JobLauncherServerOperationsPro;

import java.util.ArrayList;
import java.util.List;

@Singleton
public class RemoteServerPro extends RemoteServer
                             implements JobLauncherServerOperationsPro, DatabricksServerOperations
{
   @Inject
   public RemoteServerPro(Session session,
                          EventBus eventBus,
                          final SatelliteManager satelliteManager,
                          Provider<ConsoleProcess.ConsoleProcessFactory> pConsoleProcessFactory)
   {
      super(session, eventBus, satelliteManager, pConsoleProcessFactory);
   }

   @Override
   public void getJobConnectionStatus(final ServerRequestCallback<String> requestCallback)
   {
      JSONArray params = new JSONArray();
      params.set(0, new JSONString(clientInitId_));
      params.set(1, new JSONString(connectionMsgId_));
      sendRequest(RPC_SCOPE,
                 "get_job_connection_status",
                  params,
            new ServerRequestCallback<JsObject>() {

               @Override
               public void onResponseReceived(JsObject value)
               {
                  connectionMsgId_ = value.getElement("id").toString();
                  String message = value.getElement("message").toString();

                  requestCallback.onResponseReceived(message);
               }
               @Override
               public void onError(ServerError error)
               {
                  requestCallback.onError(error);
               }
            });
   }

   @Override
   public void startLauncherJobStatusStream(String jobId,
                                            ServerRequestCallback<Boolean> callback)
   {
      JSONArray params = new JSONArray();
      String jobSessionId = session_.getSessionInfo().getProjectId() +
            session_.getSessionInfo().getSessionId();
      params.set(0, new JSONString(jobSessionId));
      params.set(1, new JSONString(jobId));
      sendRequest(JOB_LAUNCHER_RPC_SCOPE, "start_status_stream", params, callback);
   }

   @Override
   public void stopLauncherJobStatusStream(String jobId,
                                           ServerRequestCallback<Boolean> callback)
   {
      JSONArray params = new JSONArray();
      String jobSessionId = session_.getSessionInfo().getProjectId() +
            session_.getSessionInfo().getSessionId();
      params.set(0, new JSONString(jobSessionId));
      params.set(1, new JSONString(jobId));
      sendRequest(JOB_LAUNCHER_RPC_SCOPE, "stop_status_stream", params, callback);
   }

   @Override
   public void refreshLauncherJobs(ServerRequestCallback<Void> callback)
   {
      sendRequest(RPC_SCOPE, "launcher_jobs_refresh", callback);
   }

   @Override
   public void resetLauncherJobs(ServerRequestCallback<Void> callback)
   {
      sendRequest(RPC_SCOPE, "launcher_jobs_reset", callback);
   }

   @Override
   public void controlLauncherJob(String jobId,
                                  String operation,
                                  ServerRequestCallback<Boolean> callback)
   {
      JSONArray params = new JSONArray();
      params.set(0, new JSONString(jobId));
      params.set(1, new JSONString(operation));
      sendRequest(JOB_LAUNCHER_RPC_SCOPE, "control_job", params, callback);
   }

   @Override
   public void submitLauncherJob(LauncherJob launcherJob, ServerRequestCallback<LauncherJob> callback)
   {
      String endpoint = launcherJob.audited ? "submit_audited_job" : "submit_job";
      JSONArray params = new JSONArray();
      params.set(0, new JSONObject(AdaptObject.fromJsInterop(launcherJob)));
      sendRequest(JOB_LAUNCHER_RPC_SCOPE, endpoint, params, null, "job", new ServerRequestCallback<JsObject>()
      {
         @Override
         public void onResponseReceived(JsObject response)
         {
            callback.onResponseReceived(AdaptObject.asLauncherJob(response));
         }

         @Override
         public void onError(ServerError error)
         {
            callback.onError(error);
         }
      });
   }

   @Override
   public void launchSession(String sessionUrl,
                             String username,
                             LaunchSpec launchSpec,
                             ServerRequestCallback<Boolean> callback)
   {
      JSONObject kwparams = new JSONObject();
      kwparams.put("session_url", new JSONString(sessionUrl));
      kwparams.put("username", new JSONString(username));
      kwparams.put("launch_parameters",
            launchSpec != null ? new JSONObject(AdaptObject.fromJsInterop(launchSpec)) :
                                 JSONNull.getInstance());
      sendRequest(JOB_LAUNCHER_RPC_SCOPE, "launch_session", null, kwparams, callback);
   }

   @Override
   public void getJobs(
         List<String> fields,
         List<String> statuses,
         List<String> tags,
         ServerRequestCallback<List<LauncherJob>> callback)
   {
      JSONObject kwparams = new JSONObject();
      kwparams.put("fields", JSONUtils.toJSONStringArray(fields));
      kwparams.put("statuses", JSONUtils.toJSONStringArray(statuses));
      kwparams.put("tags", JSONUtils.toJSONStringArray(tags));
      
      sendRequest(JOB_LAUNCHER_RPC_SCOPE, "get_jobs", null, kwparams, "jobs",
            new ServerRequestCallback<JsArray<JsObject>>()
      {
         @Override
         public void onResponseReceived(JsArray<JsObject> response)
         {
            ArrayList<LauncherJob> jobs = new ArrayList<>(response.length());
            for (int i = 0; i < response.length(); i++)
            {
               jobs.add(AdaptObject.asLauncherJob(response.get(i)));
            }
            callback.onResponseReceived(jobs);
         }
   
         @Override
         public void onError(ServerError error)
         {
            callback.onError(error);
         }
      });
   }
   
   @Override
   public void updateSessionLaunchParams(String sessionId,
                                         LaunchSpec launchSpec,
                                         ServerRequestCallback<Void> callback)
   {
      JSONArray params = new JSONArray();
      params.set(0, new JSONString(sessionId));
      params.set(1, launchSpec != null ? new JSONObject(AdaptObject.fromJsInterop(launchSpec)) :
                                 JSONNull.getInstance());
      sendRequest(RPC_SCOPE, "update_session_launch_params", params, callback);
   }
   
   @Override
   public void validateJobsConfig(ServerRequestCallback<Boolean> callback)
   {
      sendRequest(RPC_SCOPE, "validate_jobs_config", callback);
   }
   
   @Override
   public void getJobContainerUser(ServerRequestCallback<JobContainerUser> callback)
   {
      sendRequest(RPC_SCOPE, "get_job_container_user", callback);
   }

   private String connectionMsgId_ = "";

   @Override
   public void performDatabricksRequest(DatabricksRequest dro, ServerRequestCallback<DatabricksResponse> callback) {
      JSONArray params = new JSONArray();
      params.set(0, new JSONString(dro.getApiPath()));
      params.set(1, new JSONString(dro.getApiType()));
      params.set(2, new JSONString(dro.getParams()));
      sendRequest(RPC_SCOPE, "databricks_request", params, callback);
   }

   /**
    * Retrieves the Connection objects corresponding to Databricks connections.
    * @param activeConnectionsOnly If "true", only active connections are returned.
    * @param callback The callback to invoke when the request completes.
    */
   public void getDatabricksConnections(boolean activeConnectionsOnly,
                                        ServerRequestCallback<JsArray<Connection>> callback)
   {
      JSONArray params = new JSONArray();
      params.set(0, new JSONString(String.valueOf(activeConnectionsOnly)));
      sendRequest(RPC_SCOPE, "databricks_get_connections", params, callback);
   }

   public void getNewConnectionContextDatabricks(ServerRequestCallback<NewConnectionContext> callback)
   {
      sendRequest(RPC_SCOPE, "get_new_connection_context_databricks", callback);
   }

   @Override
   public void getDatabricksAuthenticationState(ServerRequestCallback<DatabricksAuthenticationState> callback) {
      sendRequest(RPC_SCOPE, "databricks_get_authentication_state", callback);
   }

   /**
    * Sets the selected cluster ID to create a new connection for.
    * @param clusterId The cluster ID to create a new connection for.
    */
   public void setDatabricksSelectedClusterId(String clusterId, ServerRequestCallback<Void> callback)
   {
      JSONArray params = new JSONArray();
      params.set(0, new JSONString(clusterId));
      sendRequest(RPC_SCOPE, "databricks_set_selected_cluster_id", params, callback);
   }
}
