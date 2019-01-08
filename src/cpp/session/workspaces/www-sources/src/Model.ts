/*
 * Model.ts
 *
 * Copyright (C) 2018 by RStudio, Inc.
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
   private statusXHR: XMLHttpRequest | null;
   private model: DisplayModel | null;
   private callback: ((model: DisplayModel, updatedSessions: string[]) => void) | null;
   private hidden: string;
   private pendingSession: INewSession | null; 

   constructor() {
      this.timestamp = 0;
      this.modelXHR = null;
      this.statusXHR = null;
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
   }

   /**
    * Allocates a new session URL. Note that this doesn't actually start the R session; it just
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
      xhr.send(JSON.stringify(req));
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
      xhr.send();
   }

   /**
    * Retrieves all the jobs associated with the given session.
    */
   public getSessionJobs(session: ISession, 
                         onSuccess: (result: ISessionJobResult) => void,
                         onError: (error: string) => void)
   {
      const xhr = new XMLHttpRequest();
      xhr.open('post', '/job_launcher_rpc/get_jobs');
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
      xhr.send(JSON.stringify({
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
      xhr.open('post', '/job_launcher_rpc/get_job');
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
      xhr.send(JSON.stringify({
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
      xhr.open('post', '/job_launcher_rpc/get_jobs');
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.onload = evt => {
         let result: ISessionJobResult | null = null;

         try {
            result = JSON.parse(xhr.responseText);
         } catch (e) {
            onError("Could not find running job: " + xhr.responseText);
         }

         if (result !== null) {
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
      xhr.send(JSON.stringify({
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
    * Launches a new session. Note that the session ID must already be allocated.
    */
   public launchSession(newSession: INewSession, params: LaunchSpec, username: string, deleteSessionOnFailure: boolean): void {
      const that = this;
      // we have a new session URL, but no session yet; invoke a session launch with the
      // desired parameters
      $.ajax("/job_launcher_rpc/launch_session", {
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
            // already running
            if (session.id === this.pendingSession.id &&
                session.job_status === "Running" &&
                (Date.now() - this.pendingSession.when) < 2000) {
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

         const contentType = xhr.getResponseHeader("Content-Type");
         const contentLength = xhr.getResponseHeader("Content-Length") || "";
         if (contentType === "text/html" && parseInt(contentLength, 10) > 256) {
            // This endpoint should return JSON. If it returns a long HTML page, the user is likely
            // signed out; redirect them to the sign-in page. 
            alert("You must sign in to view this page.");
            window.location.href = "../../../auth-sign-in.htm";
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
            if (that.statusXHR === null || 
                that.statusXHR.readyState !== XMLHttpRequest.LOADING) {
               that.startStatusXHR();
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
      xhr.send();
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
    * Reloads the model immediately by requesting updated data as of time 0 (all data)
    */
   private reloadModelNow(): void {
      this.startXHR(0);
   }

   /**
    * Deletes the directory associated with the given session ID.
    */
   private deleteSessionDir(sessionId: string) {
      // clean up session directory
      $.ajax("delete_session_dir", {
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
      const description = error.properties["description"]; 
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
   private startStatusXHR() {
      // Record number of bytes observed so far
      let statusBytes = 0;

      // Define the request to invoke status streaming
      this.statusXHR = new XMLHttpRequest();
      this.statusXHR.open('POST', '/job_launcher_rpc/status_stream');
      this.statusXHR.setRequestHeader("Content-Type", "application/json");
      this.statusXHR.onprogress = progress => {
         if (this.statusXHR === null) {
            return;
         }

         const contentType = this.statusXHR.getResponseHeader("Content-Type");
         // Don't attempt to parse non-JSON, or errors
         if (contentType !== null && contentType !== "application/json") {
            alert("Unexpected job status type " + this.statusXHR.responseType + 
                     " (" + this.statusXHR.status + ": " + this.statusXHR.statusText + ")");
            return;
         }

         // Slice off the piece of the status response we haven't seen yet
         let result = this.statusXHR.responseText.substr(statusBytes);

         // Consume as many bytes of the status output as we can parse, one line at a time.
         while (result.length > 0) {
            const pos = result.indexOf("\n");
            if (pos < 0)
            {
               // No more JSON to parse
               break;
            }

            // Consume the line
            const line = result.substring(0, pos);
            statusBytes += (pos + 1); 
            result = result.substr(pos + 1);

            // Ignore empty lines
            if (line.length < 1) {
               continue;
            }

            // Ignore "End of file"; happens when server goes down while status stream is in place
            // -- no further parsing to be done
            if (line === "End of file") {
               break;
            }

            // Parse the line
            let update: IJobStatusUpdate | null = null;
            try {
               update = JSON.parse(line) as IJobStatusUpdate;
            } catch(e) {
               alert("Can't parse job status JSON '" + line + "'");
            }
            if (update !== null && this.model !== null) {
               const sessionId = this.model.updateJobStatus(update);
               if (this.callback !== null && sessionId !== null) {
                  this.callback(this.model, [sessionId]);
               }
            }
         }
      };
      this.statusXHR.send(JSON.stringify({
         method: "status_stream",
         params: [
            "",  // no specific session
            "*", // all jobs
         ]}
      ));
   }
}
