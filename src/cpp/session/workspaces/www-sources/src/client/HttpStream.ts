/*
 * HttpStream.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

/**
 * HttpStream handles streaming output from an HTTP endpoint. Given a callback, it will listen to
 * streaming JSON from the endpoint and invoke the callback for each complete line of successfully
 * parsed JSON received.
 */

import { JSONPrimitive } from './Interface';

export default class HttpStream<Type> {
   private request: XMLHttpRequest;

   constructor(
     endpoint: string,
     csrfToken: string | undefined,
     callback: (content: Type) => void,
     error?: (error: string) => void
   ) {
     let bytesSeen = 0;

     this.request = new XMLHttpRequest();
     this.request.open('POST', endpoint);
     this.request.setRequestHeader('Content-Type', 'application/json');
     if (csrfToken) {
       this.request.setRequestHeader('X-RS-CSRF-Token', csrfToken);
     }
     this.request.addEventListener('progress', () => {
       // Ensure request is ongoing
       if (this.request === null) {
         return;
       }

       const contentType = this.request.getResponseHeader('Content-Type');

       // Don't attempt to parse non-JSON, or errors
       if (contentType !== null && contentType !== 'application/json') {
         error?.(
           'Unexpected JSON stream content type ' +
                  this.request.responseType +
                  ' (' +
                  this.request.status +
                  ': ' +
                  this.request.statusText +
                  ')'
         );
         return;
       }

       // Slice off the piece of the status response we haven't seen yet
       let result = this.request.responseText.substr(bytesSeen);

       // Consume as many bytes of the status output as we can parse, one line at a time.
       const errors = [];
       while (result.length > 0) {
         const pos = result.indexOf('\n');
         if (pos < 0) {
           // No more JSON to parse
           break;
         }

         // Consume the line
         const line = result.substring(0, pos);
         bytesSeen += pos + 1;
         result = result.substr(pos + 1);

         // Ignore empty lines
         if (line.length < 1) {
           continue;
         }

         // Ignore "End of file"; happens when server goes down while status stream is in place
         // -- no further parsing to be done
         if (line === 'End of file') {
           break;
         }

         // Parse the line
         let update: Type | undefined;
         try {
           update = JSON.parse(line) as Type;
         } catch (e) {
           errors.push('Can\'t parse HTTP stream JSON \'' + line + '\'');
           console.error(e);
         }

         if (update) { callback(update); }
       }
       if (errors.length) {
         error?.(`Http Stream encountered parsing errors:\n${errors.join('\n')}`);
       }
     });
   }

   public begin(payload: JSONPrimitive) {
     this.request.send(JSON.stringify(payload));
   }

   public close() {
     this.request.abort();
   }

   public readyState(): number {
     return this.request.readyState;
   }

   public isStreaming(): boolean {
     return this.request.readyState === XMLHttpRequest.OPENED ||
            this.request.readyState === XMLHttpRequest.HEADERS_RECEIVED ||
            this.request.readyState === XMLHttpRequest.LOADING;
   }
}
