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
import { handle401 } from './Navigation';

export default class HttpStream<Type> {
  private request: XMLHttpRequest;
  private idleTimeout = 0;
  private lastUpdateTime = 0;
  private closedExplicitly = false;

  constructor(
    endpoint: string,
    csrfToken: string | undefined,
    callback: (content: Type) => void,
    errorCallback?: (errorCallback: string) => void,
    closeCallback? : () => void
  ) {
    let bytesSeen = 0;

    this.request = new XMLHttpRequest();
    this.request.open('POST', endpoint);
    this.request.setRequestHeader('Content-Type', 'application/json');
    if (csrfToken) {
      this.request.setRequestHeader('X-RS-CSRF-Token', csrfToken);
    }
    this.request.addEventListener('progress', () => {
      handle401(this.request);
      // Ensure request is ongoing
      if (this.request === null || this.closedExplicitly) {
        return;
      }

      this.lastUpdateTime = Date.now();

      const contentType = this.request.getResponseHeader('Content-Type');

      // Don't attempt to parse non-JSON, or errors
      if (contentType !== null && contentType !== 'application/json') {
        errorCallback?.(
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
      let incompleteLine = "";

      // Consume as many bytes of the status output as we can parse, one line at a time.
      const errors = [];
      while (result.length > 0) {
        const pos = result.indexOf('\n');
        if (pos < 0) {
          // Append the current result to the incomplete line
          incompleteLine += result;
          break;
        }

        // if there's an incomplete line prepend it
        let line = result.substring(0, pos);
        if (incompleteLine.length > 0) {
          line = incompleteLine + line;
          incompleteLine = "";
        }

        bytesSeen += pos + 1;
        result = result.substr(pos + 1);

        // Ignore empty lines
        if (line.length < 1) {
          continue;
        }

        // Ignore "End of file"; happens when server goes down while status stream is in place
        if (line === 'End of file') {
          break;
        }

        try {
          // Parse the line
          const update = JSON.parse(line);
         
          if (update === null) {
            errors.push('Received null JSON object');
          } else if (update.error) {
            // Check if an error was returned
            const errorInner = update.error;

            let errorMsg;
            if (errorInner) {
              if (errorInner.code === 3) { // Job not found shouldn't trigger an actual error since this is normal
                continue; // Skip this line instead of breaking the loop
              }
              errorMsg = 'Json error from stream: ' + endpoint + ': ' + errorInner.code + ': ' + errorInner.message;
            } else {
              errorMsg = 'Malformed error JSON: missing "error" details in ' + line;
            }
            if (errorMsg) {
              errors.push(errorMsg);
            }
          } else {
            callback(update);
          }
        }
        catch (e) {
          errors.push('Can\'t parse HTTP error JSON \'' + result + '\'');
          console.error(e); 
        }

      }
      if (errors.length) {
        if (errors.length == 1)
          errorCallback?.(errors[0]);
        else
          errorCallback?.(`Http Stream encountered errors:\n${errors.join('\n')}`);
      }
    });

    this.request.addEventListener('loadend', () => {
      closeCallback?.();
    });
  }

  public begin(payload: JSONPrimitive) {
    this.request.send(JSON.stringify(payload));
  }

  public close() {
    this.closedExplicitly = true;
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

  public getClosedExplicitly(): boolean {
    return this.closedExplicitly;
  }

  private checkIdleTimeout(): boolean {
    if (this.lastUpdateTime !== 0) {
      const delta = Date.now() - this.lastUpdateTime;
      if (delta > this.idleTimeout) {
        this.close(); // This will call closeCallback if set
        return true;
      }
    }
    return false;
  }

  public setIdleTimeout(timeoutMillis: number) {
    if (this.idleTimeout === timeoutMillis)
      return;

    this.idleTimeout = timeoutMillis;
    if (this.checkIdleTimeout())
      return;

    const idleTimeoutTimer = window.setInterval(() => {
      if (this.checkIdleTimeout()) {
        window.clearInterval(idleTimeoutTimer);
      }
    }, this.idleTimeout);
  }
}
