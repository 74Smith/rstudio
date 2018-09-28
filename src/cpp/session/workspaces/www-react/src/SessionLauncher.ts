/*
 * SessionLauncher.ts
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

/* tslint:disable:no-reference */
/// <reference path="../../../../server/launcher/www-launcher/js/launcher.d.ts" />

interface IErrorProperties {
   [propertyName: string]: string;
}

interface ILaunchError {
   code: string;
   message: string;
   error: ILaunchError;
   properties: IErrorProperties;
}

export default class SessionLauncher {
   
   constructor(readonly params: LaunchSpec,
               readonly username: string, 
               readonly projectId: string,
               readonly workingDir: string)
   {
   }

   public getErrorMessage(error: ILaunchError) : string {
      // tslint:disable:no-string-literal
      const description = error.properties["description"]; 
      const message = error.error.message || error.message || ""; 

      if (typeof description === "undefined") {
         return message;
      } else {
         return `${message}: ${description}`;
      }
   }

   public deleteSessionDir(sessionId: string) {
      // clean up session directory
      $.ajax("delete_session_dir", {
        data: JSON.stringify({
           session_id: sessionId
        }),
        method: "POST",
     });
   }

   public launch(): void {
      const that = this;
      // allocate a new session URL
      $.ajax("new_session_url", {
         contentType: "application/json",
         data: JSON.stringify({
            launch_parameters: that.params, 
            project_id: that.projectId,
            working_directory: that.workingDir
         }),
         dataType: "json",
         error: (jqXHR, exception) => {
            if (jqXHR.statusText !== "abort") {
               alert("Could not allocate a new session.\n" +
                     jqXHR.statusText + ": " + exception);
            }
         },
         method: "POST",
         success: (newSession: INewSession) => {
            newSession.when = Date.now();
            that.launchSession(newSession);
         },
      });
   }

   /**
    * Re-launches an existing session (i.e. resumes suspended)
    */
   public relaunch(session: ISession) {
      this.launchSession({
         id: session.id, 
         url: session.url,
         when: Date.now()
      });
   }

   public launchSession(newSession: INewSession): void {
      const that = this;
      // we have a new session URL, but no session yet; invoke a session launch with the
      // desired parameters
      $.ajax("job_launcher_rpc/launch_session", {
         contentType: "application/json; charset=utf-8",
         data: JSON.stringify({
           launch_parameters: that.params,
           session_url: newSession.url,
           username: that.username,
         }),
         dataType: "json",
         error: (jqXHR, exception) => {
            alert("Could not start the session.\n" + jqXHR.statusText + "\n" + exception);
         },
         method: "POST",
         success: (result) => {
            if (typeof result.error === "undefined") {

               // TODO: notify model and reload immediately
               return;
            }
              
            // launched failed - cleanup session directory and notify user
            that.deleteSessionDir(newSession.id);
          
            const error: ILaunchError = result.error;
            const errorMessage = that.getErrorMessage(error);
            alert("Could not launch session.\n" + errorMessage);
         }, 
      });
   }
}

