/*
 * SessionLauncher.ts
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

/* tslint:disable:no-reference */

import { 
   INewSession,
   ISession,
   JSONPrimitive 
} from "./Interface";
import Model from "./Model";

export default class SessionLauncher {
   constructor(
      readonly remote: Model,
      readonly workbench: string,
      readonly params: LaunchSpec,
      readonly username: string,
      readonly projectId: string,
      readonly workingDir: string,
      readonly path: string = "",
      readonly name: string = ""
   ) {}

   public async launch(forceNav = false) {
      // allocate a new session URL

      const response = await fetch("new_session_url", {
         method: "POST",
         headers: {
            "Content-Type": "application/json",
         },
         body: JSON.stringify({
            launch_parameters: this.params,
            name: this.name,
            path: this.path,
            project_id: this.projectId,
            workbench: this.workbench,
            working_directory: this.workingDir,
         }),
      });

      let responseJson: JSONPrimitive = {};
      try {
         responseJson = await response.json();
      } catch (err) {
         throw Error("There was an error parsing the response from the server");
      } finally {
         if (response.status !== 200) {
            // display some error string from the response here
            throw Error(`Could not allocate a new session.\n${response.statusText}\n`);
         }

         const newSession = responseJson as INewSession;
         newSession.when = Date.now();
         try {
            await this.launchSession(newSession, this.workbench, true, forceNav);
         } catch (err) {
            throw err;
         }
      }
   }

   /**
    * Re-launches an existing session (i.e. resumes suspended) and
    * updates session's launch parameters
    *
    */
   public async relaunch(session: ISession, forceNav = false) {
      const response = await fetch("update_session_launch_params", {
         method: "POST",
         headers: {
            "Content-Type": "application/json",
         },
         body: JSON.stringify({
            launch_parameters: this.params,
            session_id: session.id,
         }),
      });

      if (response.status !== 200) {
         // display some error string from the response here
         throw Error(`Could not update launcher parameters.\n${response.statusText}\n`);
      }

      try {
         await this.launchSession(
            {
               id: session.id,
               project_id: session.project_id,
               url: session.url,
               when: Date.now(),
            },
            "RStudio",
            false,
            forceNav
         );
      } catch (err) {
         throw err;
      }
   }

   public async launchSession(
      newSession: INewSession,
      workbench: string,
      deleteSessionOnFailure: boolean,
      forceNav = false
   ) {
      try {
         this.remote.launchSession(
            newSession,
            this.params,
            this.username,
            workbench,
            deleteSessionOnFailure,
            forceNav
         );
      } catch (err) {
         throw err;
      }
   }
}
