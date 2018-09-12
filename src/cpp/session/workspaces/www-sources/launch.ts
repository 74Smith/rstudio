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

class SessionLauncher {
   
   constructor(readonly params: LaunchSpec,
               readonly username: string, 
               readonly projectId: string,
               readonly workingDir: string)
   {
   }

   /**
    * Allocates a new session, and launches it.
    */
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
            // if we launched successfully, begin waiting for the new session to appear
            onSuccess(newSession);
         }, 
         error: function(jqXHR, exception) {
            // console log so we know what happened
            console.log("Could not launch new session.\n" +
                  jqXHR.statusText + ": " + exception);
         }
      });
   }
}

