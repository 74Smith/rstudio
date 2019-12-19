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

import Model from './Model'


export default class SessionLauncher {
   
   constructor(readonly remote: Model,
               readonly workbench: string,
               readonly params: LaunchSpec,
               readonly username: string, 
               readonly projectId: string,
               readonly workingDir: string,
               readonly path: string = "",
               readonly name: string = "")
   {
   }

   public launch(forceNav: boolean = false): void {
      const that = this;
      // allocate a new session URL
      $.ajax("new_session_url", {
         contentType: "application/json",
         data: JSON.stringify({
            launch_parameters: that.params,
            name: that.name,
            path: that.path,
            project_id: that.projectId,
            workbench: that.workbench,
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
            that.launchSession(newSession, that.workbench, true, forceNav);
         },
      });
   }

   /**
    * Re-launches an existing session (i.e. resumes suspended) and
    * updates session's launch parameters
    *
    */
   public relaunch(session: ISession,
                   forceNav: boolean = false) {
      const that = this;
      $.ajax("update_session_launch_params", {
         contentType: "application/json",
         data: JSON.stringify({
            launch_parameters: that.params,
            session_id: session.id
         }),
         error: (jqXHR, exception) => {
            if (jqXHR.statusText !== "abort") {
               alert("Could not update launcher parameters.\n" +
                  jqXHR.statusText + ": " + exception);
            }
         },
         method: "POST",
         success: () => {
            this.launchSession({
               id: session.id,
               url: session.url,
               project_id: session.project_id,
               when: Date.now()
            }, "RStudio", false, forceNav);
         }
      });
   }

   public launchSession(newSession: INewSession, 
                        workbench: string, 
                        deleteSessionOnFailure: boolean,
                        forceNav: boolean = false): void {
      this.remote.launchSession(newSession, 
                                this.params, 
                                this.username, 
                                workbench, 
                                deleteSessionOnFailure,
                                forceNav);
   }
}

