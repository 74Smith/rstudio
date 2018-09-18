/*
 * launch.ts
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

/// <reference path="../../../server/launcher/www-sources/launcher.ts" />
/// <reference path="model.ts" />

interface ErrorProperties {
   [propertyName: string]: string;
}

interface LaunchError {
   code: string;
   message: string;
   error: LaunchError;
   properties: ErrorProperties;
}

class SessionLauncher {
   
   constructor(readonly params: LaunchSpec,
               readonly username: string, 
               readonly projectId: string,
               readonly workingDir: string)
   {
   }

   getErrorMessage(error: LaunchError) : string {
      let description = error.properties["description"];
      let message = error.error.message || error.message || ""; 

      if (typeof description === "undefined")
         return message;
      else
         return `${message}: ${description}`;
   }

   deleteSessionDir(sessionId: string) {
      // clean up session directory
      $.ajax("delete_session_dir", {
        method: "POST",
        data: JSON.stringify({
           session_id: sessionId
        })
     });
   }

   launch(onSuccess: (NewSession) => void): void {
      let that = this;
      // allocate a new session URL
      let request = $.ajax("new_session_url", {
         method: "POST",
         dataType: "json",
         contentType: "application/json",
         data: JSON.stringify(<NewSessionRequest>{
            project_id: that.projectId,
            working_directory: that.workingDir,
            launch_parameters: that.params
         }),
         success: function(newSession: NewSession) {
            newSession.when = Date.now();
            that.launchSession(newSession, onSuccess);
         },
         error: function(jqXHR, exception) {
            if (jqXHR.statusText !== "abort") {
               alert("Could not allocate a new session.\n" +
                     jqXHR.statusText + ": " + exception);
            }
         }
      });
   }

   /**
    * Re-launches an existing session (i.e. resumes suspended)
    */
   relaunch(session: Session, onSuccess: (NewSession) => void) {
      this.launchSession({
         url: session.url,
         id: session.id, 
         when: Date.now()
      }, onSuccess);
   }

   launchSession(newSession: NewSession, onSuccess: (NewSession) => void): void {
      let that = this;
      // we have a new session URL, but no session yet; invoke a session launch with the
      // desired parameters
      $.ajax("job_launcher_rpc/launch_session", {
         method: "POST",
         data: JSON.stringify({
           session_url: newSession.url,
           username: that.username,
           launch_parameters: that.params
         }),
         contentType: "application/json; charset=utf-8",
         dataType: "json",
         success: function(result) {
            if (typeof result.error === "undefined") {
               onSuccess(newSession);
               return;
            }
              
            // launched failed - cleanup session directory and notify user
            that.deleteSessionDir(newSession.id);
          
            let error : LaunchError = result.error;
            let errorMessage = that.getErrorMessage(error);
            alert("Could not launch session.\n" + errorMessage);
         }, 
         error: function(jqXHR, exception) {
            // console log so we know what happened
            console.log("Could not launch new session.\n" +
                  jqXHR.statusText + ": " + exception);
         }
      });
   }
}

