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
   private model: DisplayModel;

   constructor() {
      this.timestamp = 0;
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

   public beginPoll(onData: (model: IModel) => void): void {
      const xhr = new XMLHttpRequest();
      xhr.open('get', 'model?timestamp=' + this.timestamp);
      xhr.onload = evt => {
         let result: IModel;

         // Parse the result
         try {
            result = JSON.parse(xhr.responseText);
            this.model = new DisplayModel(result);
            onData(this.model.model);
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
}
