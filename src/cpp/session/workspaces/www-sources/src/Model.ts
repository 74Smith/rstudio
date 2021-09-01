/*
 * Model.ts
 *
 * Copyright (C) 2021 by RStudio, PBC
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

import DisplayModel from "./DisplayModel"
import HttpStream from "./HttpStream"

interface IErrorProperties {
   [propertyName: string]: string;
}

interface ILaunchError {
   code: string;
   message: string;
   error: ILaunchError;
   properties: IErrorProperties;
}

/**
 * The Model stores the data model that drives the components (the DisplayModel), and manages most
 * of the server communication and synchronization to the model.
 */
export default class Model {
   private timestamp: number;
   private modelXHR: XMLHttpRequest | null;
   private statusStream: HttpStream<IJobStatusUpdate> | null;
   private model: DisplayModel | null;
   private callback: ((model: DisplayModel, updatedSessions: string[]) => void) | null;
   private hidden: string;
   private pendingSession: INewSession | null; 
   private forceNav: boolean = false;
   private csrfToken: string;

   // The server homepage is displayed at "<root>/s/sessionid/workspaces/"; we need to go up three
   // levels to reach the <root>. Note that we can't just request methods at "/" since the server
   // <root> URL may be behind a reverse-proxied path, such that the ultimate RPC url path is
   // something like:
   // https://servername/rstudio/job_launcher_rpc.
   private rpcUrlPrefix = "../../..";

   constructor() {
      this.timestamp = 0;
      this.modelXHR = null;
      this.statusStream = null;
      this.callback = null;
      this.hidden = "";
      this.pendingSession = null;
      this.model = null;
      
      /* tslint:disable:no-string-literal */
      // Ascertain and store the browser's hidden page API names
      let visibilityChange = "" 
      if (typeof document.hidden !== "undefined") {
         this.hidden = "hidden";
         visibilityChange = "visibilitychange";
      } else if (typeof document["mozHidden"] !== "undefined") {
         this.hidden = "mozHidden";
         visibilityChange = "mozvisibilitychange";
      } else if (typeof document["msHidden"] !== "undefined") {
         this.hidden = "msHidden";
         visibilityChange = "msvisibilitychange";
      } else if (typeof document["webkitHidden"] !== "undefined") {
         this.hidden = "webkitHidden";
         visibilityChange = "webkitvisibilitychange";
      }

      const that = this;
      // Register for page visibility changes if we've got them
      if (typeof document.addEventListener !== "undefined" && 
          typeof document[this.hidden] !== "undefined") {
        
         // Handle page visibility change   
         document.addEventListener(visibilityChange, () => {
               if (that.pageIsHidden()) {
                  that.cancelActiveUpdate();
               } else {
                  that.startXHR(this.timestamp);
               }
            }, 
            false
         );
      }

      // Read the CSRF token from the document head
      const metas = document.getElementsByTagName("meta");

      // tslint is too dumb to realize that 'metas' is a NodeListOf<>, which is not iterable and
      // therefore can't use the simpler for..of form it prefers.
      // tslint:disable:prefer-for-of
      for (let i = 0; i < metas.length; i++) {
         if (metas[i].getAttribute("name") === "rs-csrf-token") {
            const val = metas[i].getAttribute("content");
            if (val != null) {
               this.csrfToken = val;
            }
         }
      }
   }

   /**
    * Allocates a new session URL. Note that this doesn't actually start the session; it just
    * creates an ID for it so it's URL-addressable. We do this as a precursor to actually launching
    * it when launches are done explicitly using the job launcher.
    */
   public newSessionUrl(req: INewSessionRequest, 
                        onSuccess: (newSession: INewSession) => void)
   {
      const xhr = new XMLHttpRequest();
      xhr.open('post', 'new_session_url');
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.onload = evt => {
         let result: INewSession | null = null;
         try {
            result = JSON.parse(xhr.responseText);
         }
         catch(e) {
            alert("Could not create new session: unable to parse '" + 
               xhr.responseText + "'");
            return;
         }

         if (result !== null) {
            if (typeof(result.url) === "undefined") {
               alert("Could not create new session: " + xhr.responseText);
            }
            onSuccess(result);
         } 
      };
      xhr.onerror = evt => {
         if (xhr.statusText !== "abort") {
            alert("Error creating new session: " + xhr.statusText);
         }
      }
      this.postXHR(xhr, JSON.stringify(req));
   }

   /**
    * Alter a session (rename, etc.).
    */
   public relabelSession(session: string, data: string,
                         onSuccess: () => void, 
                         onError: (error: string) => void) {
      const that = this;
      const xhr = new XMLHttpRequest();
      xhr.open('post', "set_session_label?sessionId=" + session);
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.onload = evt => {
         onSuccess();
         that.reloadModelNow();
      }
      xhr.onerror = evt => {
         if (xhr.statusText !== "abort") {
            let err = "Error setting session name.";
            err += "\n" + xhr.responseText;

            onError(err);
         }
      }
      this.postXHR(xhr, data);
   }

   /**
    * Performs an operation (suspend, kill, etc.) on a group of sessions.
    */
   public performSessionOp(op: string, sessions: string[], 
                           onSuccess: () => void, 
                           onError: (error: string) => void) {
      const xhr = new XMLHttpRequest();
      xhr.open('get', op + "_sessions?sessionIds=" + sessions.join(","));
      xhr.onload = evt => {
         onSuccess();
      }
      xhr.onerror = evt => {
         if (xhr.statusText !== "abort") {
            let err = "";
            if (op === "shutdown") {
                err = "Error shutting down sessions.";
            }
            else if (op === "kill") {
                err = "Error force quitting sessions.";
            }
            else if (op === "suspend") {
                err = "Error suspending sessions.";
            }

            err += "\n" + xhr.responseText;

            onError(err);
         }
      }
      this.getXHR(xhr);
   }

   /**
    * Retrieves all the jobs associated with the given session.
    */
   public getSessionJobs(session: ISession, 
                         onSuccess: (result: ISessionJobResult) => void,
                         onError: (error: string) => void)
   {
      const xhr = new XMLHttpRequest();
      xhr.open('post', this.rpcUrlPrefix + '/job_launcher_rpc/get_jobs');
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.onload = evt => {
         let result: ISessionJobResult | null = null;

         try {
            result = JSON.parse(xhr.responseText);
         } catch (e) {
            onError("Could not parse sesssion job response: " + xhr.responseText);
         }

         if (result !== null) {
            onSuccess(result);
         }
      }
      xhr.onerror = evt => {
         if (xhr.statusText !== "abort") {
            onError("Could not get session job info: " + xhr.status + " - " + xhr.statusText);
         }
      }

      // Look for jobs tagged with this session's ID. Note that even though this is a short
      // (8-character) ID, we don't need to worry about collisions since session IDs are guaranteed
      // unique per user, and RPC only returns results for the current user.
      this.postXHR(xhr, JSON.stringify({
         kwparams: {
            tags: [session.id]
         },
         method: "get_jobs"
      }));
   }

   public getJob(id: string,
                 onSuccess: (result: IJobResult) => void,
                 onError: (error: string) => void)
   {
      const xhr = new XMLHttpRequest();
      xhr.open('post', this.rpcUrlPrefix + '/job_launcher_rpc/get_job');
      xhr.onload = evt => {
         let result: IJobResult | null = null;
         try {
            result = JSON.parse(xhr.responseText);
         } catch (e)  {
            onError("Could not parse job details: " + xhr.responseText);
         }

         if (result !== null) {
            onSuccess(result);
         }
      }
      xhr.onerror = evt => {
         if (xhr.statusText !== "abort") {
            onError("Could not get job details: " + xhr.status + " - " + xhr.statusText);
         }
      }
      this.postXHR(xhr, JSON.stringify({
         method: "get_job",
         params: [ id ],
      }));
   }

   /**
    * Determines whether there's an active (pending or running) job for the given session.
    */
   public isSessionJobActive(session: ISession,
                             onResult: (result: boolean) => void,
                             onError: (error: string) => void) {
      const xhr = new XMLHttpRequest();
      xhr.open('post', this.rpcUrlPrefix + '/job_launcher_rpc/get_jobs');
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.onload = evt => {
         let result: ISessionJobResult | null = null;

         try {
            result = JSON.parse(xhr.responseText);
         } catch (e) {
            onError("Could not find running job: " + xhr.responseText);
         }

         if (result !== null && result.jobs) {
            // If any jobs were returned, the session has an active job
            onResult(result.jobs.length > 0);
         }
      }
      xhr.onerror = evt => {
         if (xhr.statusText !== "abort") {
            onError("Could not determine session job state: " + xhr.status + " - " + xhr.statusText);
         }
      }

      // Look for pending or running jobs tagged with this session's ID. We only return the ID field
      // since we only need a count of jobs
      this.postXHR(xhr, JSON.stringify({
         kwparams: {
            fields: ["id"],
            statuses: ["Pending", "Running"],
            tags: [session.id],
         },
         method: "get_jobs"
      }));
   }

   /**
    * Initiates the request to update the model with data from the server. This is invoked only
    * once, on startup; afterwards, the callback is invoked every time new data is received.
    */
   public beginPoll(callback: (model: DisplayModel, updatedSessions: string[]) => void) {
      this.callback = callback;

      // begin a new request if we don't have one in flight
      if (this.modelXHR === null) {
         this.startXHR(this.timestamp);
      }
   }

   /**
    * Starts a long-running HTTP request for job output. This HTTP request remains open indefinitely
    * as the server emits new job output JSON entries into the response.
    */
   public startJobOutputStream(jobId: string, callback: (output: IJobOutput) => void) {
      const stream = new HttpStream<IJobOutput>(
         this.rpcUrlPrefix + '/job_launcher_rpc/output_stream', this.csrfToken, callback);

      stream.begin({
         method: "output_stream",
         params: [
            "",    // no specific session
            jobId, // the job requested
         ]});
   }

   /**
    * Starts a long-running HTTP request for job status information. 
    */
   public startJobStatusStream(jobId: string, callback: (update: IJobStatusUpdate) => void) {
      const stream = new HttpStream<IJobStatusUpdate>(
         this.rpcUrlPrefix + '/job_launcher_rpc/status_stream', this.csrfToken, callback);

      stream.begin({
         method: "status_stream",
         params: [
            "",    // no specific session
            jobId, // the job requested
         ]});
   }

   /**
    * Starts a long-running HTTP request for job resource utilization.
    */
   public startJobResourceStream(jobId: string, 
      callback: (update: IJobResourceUtilization) => void) {
      const stream = new HttpStream<IJobResourceUtilization>(
         this.rpcUrlPrefix + '/job_launcher_rpc/resource_utilization_stream', this.csrfToken, callback);

      stream.begin({
         method: "status_stream",
         params: [
            "",    // no specific session
            jobId, // the job requested
         ]});
   }

   /**
    * Launches a new session. Note that the session ID must already be allocated.
    */
   public launchSession(newSession: INewSession, 
                        params: LaunchSpec, 
                        username: string, 
                        workbench: string, 
                        deleteSessionOnFailure: boolean,
                        forceNav: boolean = false): void {
      const that = this;
      // we have a new session URL, but no session yet; invoke a session launch with the
      // desired parameters
      $.ajax(this.rpcUrlPrefix + "/job_launcher_rpc/launch_session", {
         beforeSend: (req: XMLHttpRequest) => {
            req.setRequestHeader("X-RS-CSRF-Token", this.csrfToken);
         },
         contentType: "application/json; charset=utf-8",
         data: JSON.stringify({
            kwparams: {
               "launch_parameters": params,
               "session_url":       newSession.url,
               "username":          username
            },
            method: "launch_session"
         }),
         dataType: "json",
         error: (jqXHR, exception) => {
            alert("Could not start the session.\n" + jqXHR.statusText + "\n" + exception);
         },
         method: "POST",
         success: (result) => {
            if (typeof result.error === "undefined") {
               that.pendingSession = newSession;
               that.forceNav = forceNav;

               // If launching an R session, we need to inform the IDE that we were launched via the launcher
               if (workbench === "RStudio") {
                  that.pendingSession.url = that.pendingSession.url + "?launcher=1";
               }

               that.reloadModelNow();
               return;
            }
              
            // launched failed
            if (deleteSessionOnFailure) {
               that.deleteSessionDir(newSession.id);
            }

            // notify user of failure
            const error: ILaunchError = result.error;
            const errorMessage = that.getErrorMessage(error);
            alert("Could not launch session.\n" + errorMessage);
         }, 
      });
   }

   /**
    * Returns the CSRF token currently accepted by the server.
    */
   public getCsrfToken(): string {
      return this.csrfToken;
   }

   /**
    * Reloads the model immediately by requesting updated data as of time 0 (all data)
    */
   public reloadModelNow(): void {
      this.startXHR(0);
   }

   /**
    * Loads a prepared display model; feeds it into the callback (updating the display) and
    * navigates if necessary.
    */
   private loadModel(model: DisplayModel): void {
      // cache reference to model
      this.model = model;

      if (this.callback !== null) {
         this.callback(this.model, []);
      }

      // save timestamp for replay
      this.timestamp = this.model.model.timestamp;

      // process pending session, if any
      if (this.pendingSession !== null) {
         for (const session of this.model.model.sessions) {
            // only fulfill requests that occurred fewer than a couple of seconds ago, and are
            // already running, unless we are told to always redirect to the newly created session
            if (session.id === this.pendingSession.id &&
                (session.job_status === "Running" || this.forceNav) &&
                ((Date.now() - this.pendingSession.when) < 2000) || this.forceNav) {
               window.location.href = this.pendingSession.url;
               return;
            }
         }

         // forget any pending session launch (if it didn't come back in this model refresh,
         // we aren't interested)
         this.pendingSession = null;
      }
   }

   /**
    * Starts a new XmlHTTPRequest for the raw data model. The server typically does not return data
    * if the request is less than 30s in the past (or unless new results arrive before then), so
    * pass timestamp = 0 to force a refresh.
    *
    * Automatically calls itself to perform another model refresh when complete.
    */
   private startXHR(timestamp: number): void {
      const that = this;

      // Cancel any existing model update to ensure that we don't stack requests
      this.cancelActiveUpdate();

      // Create a new XHR to manage the model update
      const xhr = new XMLHttpRequest();
      xhr.open('get', 'model?timestamp=' + timestamp);
      xhr.onload = evt => {
         let result: IModel;
         let hasJobs: boolean = false;

         if (xhr.status >= 400) {
           if (window.confirm("Error communicating with server. Error code: " + xhr.status + ". Reload page?")) {
             window.location.reload();
           } else {
             window.location.href = "../../../auth-sign-in";
           }
           return;
         }

         const contentType = xhr.getResponseHeader("Content-Type");
         const contentLength = xhr.getResponseHeader("Content-Length") || "";
         if (contentType === "text/html" && parseInt(contentLength, 10) > 256) {
           // This endpoint should return JSON. If it returns a long HTML page, the user is likely
           // signed out; redirect them to the sign-in page. 
           alert("You must sign in to view this page.");
           window.location.href = "../../../auth-sign-in";
           return;
         }

         if (contentType === "application/json") {
            // If we received JSON...
            try {
               // Parse the result
               result = JSON.parse(xhr.responseText);
               hasJobs = result.jobs !== null && result.jobs.length > 0;
            } catch (e) {
               alert("Could not parse model data: " + xhr.responseText + " (" +
                  xhr.getResponseHeader("Content-Type") + ")");
               return;
            }

            // If it looks like an error, show the error
            if (result.hasOwnProperty("error")) {
               alert("Error loading session information: " + result["error"]);
               return;
            }

            // Load the new model into the UI
            that.loadModel(new DisplayModel(result));
         }

         // Long poll again if we're not hidden
         if (!that.pageIsHidden()) {
            that.startXHR(that.timestamp);
         }

         // If the model contains any jobs, make sure we're polling for job status
         if (hasJobs) {
            if (that.statusStream === null || 
                that.statusStream.readyState() !== XMLHttpRequest.LOADING) {
               that.startStatusStream();
            }
         }

      }
      xhr.onerror = evt => {
         // Report only errors with accompanying status text
         if (xhr.statusText.length > 0 &&
             xhr.statusText !== "abort") {
            alert("Error HTTP/" + xhr.status + " fetching session information: '" + xhr.statusText + "'");
         }
      }

      // Save the XHR and submit it
      this.modelXHR = xhr;
      this.getXHR(xhr);
   }

   /**
    * Is the page currently hidden? (e.g. in a browser tab that's not active) We don't generally
    * want to keep refreshing the model if it is.
    */
   private pageIsHidden() {
      if (typeof document[this.hidden] !== "undefined") {
         return document[this.hidden];
      } else {
         return false;
      }
   }

   /**
    * Cancels the currently running XmlHTTPRequest for updated model information, if any.
    */
   private cancelActiveUpdate(): void {
      if (this.modelXHR !== null) {
         this.modelXHR.abort();
         this.modelXHR = null;
      }
   }

   /**
    * Deletes the directory associated with the given session ID.
    */
   private deleteSessionDir(sessionId: string) {
      // clean up session directory
      $.ajax("delete_session_dir", {
         beforeSend: (req: XMLHttpRequest) => {
            req.setRequestHeader("X-RS-CSRF-Token", this.csrfToken);
         },
        data: JSON.stringify({
           session_id: sessionId
        }),
        method: "POST",
     });
   }

   /**
    * Given a launch error, attempt to extract a user-friendly error.
    */
   private getErrorMessage(error: ILaunchError): string {
      // tslint:disable:no-string-literal
      const properties = error.properties;
      const description = properties["description"]; 
      const message = error.error.message || error.message || ""; 

      if (typeof description === "undefined") {
         return message;
      } else {
         return `${message}: ${description}`;
      }
   }

   /**
    * Starts a long-running HTTP request for job status information. This HTTP request remains open
    * indefinitely as the server emits new job status JSON entries into the response.
    *
    * Does not self-restart if the HTTP request closes, but will be auto-restarted as part of the
    * model refresh (which occurs about every 30 seconds) when not running.
    */
   private startStatusStream() {
      this.statusStream = new HttpStream<IJobStatusUpdate>(
         this.rpcUrlPrefix + '/job_launcher_rpc/status_stream',
         this.csrfToken,
         (update: IJobStatusUpdate) => {
            if (update !== null && this.model !== null) {
               const sessionId = this.model.updateJobStatus(update);
               if (this.callback !== null && sessionId !== null) {
                  this.callback(this.model, [sessionId]);
               }
            }
         });

      this.statusStream.begin({
         method: "status_stream",
         params: [
            "",  // no specific session
            "*", // all jobs
         ]});
   }

   private getXHR(xhr: XMLHttpRequest): void {
      xhr.setRequestHeader("X-RS-CSRF-Token", this.csrfToken);
      xhr.send();
   }

   private postXHR(xhr: XMLHttpRequest, payload: any): void {
      xhr.setRequestHeader("X-RS-CSRF-Token", this.csrfToken);
      xhr.send(payload);
   }
}
