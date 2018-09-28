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

export default class Model {
   private timestamp: number;
   private modelXHR: XMLHttpRequest | null;
   private model: DisplayModel;
   private callback: ((model: DisplayModel) => void) | null;
   private hidden: string;

   constructor() {
      this.timestamp = 0;
      this.modelXHR = null;
      this.callback = null;
      this.hidden = "";
   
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
                  that.startXHR();
               }
            }, 
            false
         );
      }
   }

   public newSessionUrl(req: INewSessionRequest, 
                        onSuccess: (newSession: INewSession) => void,
                        onError: (error: string) => void)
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
            // TODO: return error
         }

         // TODO: check for error
         
         if (result !== null) {
            onSuccess(result);
         } 
      };
      xhr.send(JSON.stringify(req));
   }

   public performSessionOp(op: string, sessions: string[], 
                           onSuccess: () => void, 
                           onError: (error: string) => void) {
      const xhr = new XMLHttpRequest();
      xhr.open('get', 'model?timestamp=' + this.timestamp);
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

   public beginPoll(callback: (model: DisplayModel) => void) {
      this.callback = callback;

      // begin a new request if we don't have one in flight
      if (this.modelXHR === null) {
         this.startXHR();
      }
   }

   private startXHR(): void {
      const xhr = new XMLHttpRequest();
      xhr.open('get', 'model?timestamp=' + this.timestamp);
      xhr.onload = evt => {
         let result: IModel;

         // Parse the result
         try {
            result = JSON.parse(xhr.responseText);
            this.model = new DisplayModel(result);
            if (this.callback !== null) {
               this.callback(this.model);
            }

            // Save timestamp for replay
            this.timestamp = this.model.model.timestamp;

            // Long poll again if we're not hidden
            if (!this.pageIsHidden()) {
               this.startXHR();
            }
         } catch (e) {
            // TODO: log error
            return;
         }

         // If it looks like an error, show the error
         if (result.hasOwnProperty("error")) {
            // TODO: show error
            return;
         }
      }
      xhr.onerror = evt => {
         // TODO: show error
      }
      xhr.send();
   }

   private pageIsHidden() {
      if (typeof document[this.hidden] !== "undefined") {
         return document[this.hidden];
      } else {
         return false;
      }
   }

   // cancel any existing update
   private cancelActiveUpdate(): void {
      if (this.modelXHR !== null) {
         this.modelXHR.abort();
         this.modelXHR = null;
      }
   }
}
