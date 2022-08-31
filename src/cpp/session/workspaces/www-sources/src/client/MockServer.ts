/*
 * MockServer.ts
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

import { createServer, IncomingMessage, Server, ServerResponse } from 'http';
import { AddressInfo } from 'net';

export interface RequestHandler {
  name: string
  matcher: RegExp
  handler: (url: URL, req: IncomingMessage, res: ServerResponse) => Promise<void | boolean>
  cleanUp?: boolean
}

const PORT = 65100;

const corsHeaders = (res: ServerResponse) => {
  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Headers', '*');
  res.setHeader('Access-Control-Allow-Methods', '*');
};

export function connectionClose(res: ServerResponse) {
  res.setHeader('Connection', 'close');
}

export function connectionKeepAlive(res: ServerResponse) {
  res.setHeader('Connection', 'keep-alive');
}

export interface MockServerParams {
  port?: number
  listen?: boolean
  operationDelay?: number
  launchDelay?: number
  useCors?: boolean
  debugRequests?: boolean
}

export default class MockServer {
  port = PORT;
  server!: Server;

  // not a map -- use array to preserve order of handlers
  // string is the url path to match (regex)
  protected handlers: RequestHandler[] = [];

  protected useCors = true;

  protected debugRequests = false;

  protected openConnections = new Set<IncomingMessage | ServerResponse>();

  constructor({ 
    port = PORT,
    listen = false,
    useCors = true,
    debugRequests = false
  }: MockServerParams) {
    this.setPort(port, listen);
    this.useCors = useCors;
    this.debugRequests = debugRequests;

    if  (useCors) {
      this.useCorsHandler();
    }
  }

  public useCorsHandler() {

    // don't add it if it's already there
    // it should always be the first handler
    if (this.handlers[0]?.name === 'CORS') { return; }

    // first add a CORS handler
    this.handlers.unshift({
      name: 'CORS', 
      matcher: /.*/g, 
      handler: (url, req, res) => {
        return new Promise((resolve, reject) => {
          url;
          req;

          res.on('error', err => {
            reject(err);
          });

          corsHeaders(res);

          if (req.method !== 'OPTIONS') {
            // pass on to the next handler
            resolve(true);
          } else {
            // respond to the cors pre-flight here

            res.on('close', () => {
              res.destroy();
              resolve();
            });

            connectionClose(res);
            res.writeHead(204);
            res.end();
          }

        });
      } 
    });
  }

  async setPort(port: number, listen = false) {
    try {
      await this.close();
    } catch (err) { console.error(err); }
    this.port = port;
    this.server = createServer((req, res) => {
      const deleteReq = () => { this.openConnections.delete(req); };
      req.on('end', deleteReq);
      req.on('close', deleteReq); 
      req.on('error', deleteReq);

      const deleteRes = () => { this.openConnections.delete(res); };
      res.on('end', deleteRes);
      res.on('close', deleteRes);
      res.on('error', deleteRes);

      this.openConnections.add(req);
      this.openConnections.add(res);

      this.handleRequest(req, res);
    });
    if (listen) {
      await this.listen(this.port);
    }
  }

  async listen(port = this.port) {
    return new Promise<void>(resolve => {
      this.server.listen(port, resolve); 
    });
  }

  async close() {
    return new Promise<void>(resolve => {
      for (const connection of this.openConnections.values()) {
        if (connection instanceof ServerResponse) { connection.end(); }
        connection.destroy();
      }
      this.openConnections.clear();

      if (!this.server) { resolve(); return; }

      this.server.close(() => {
        resolve();
      });
    });
  }

  async handleRequest(req: IncomingMessage, res: ServerResponse): Promise<void> {
    if (!req.url) { return; }

    const address = this.server.address() as AddressInfo;
    const url = new URL(`http://localhost:${address.port}${req.url}`);

    let cleanUpResponse = true;

    if (this.debugRequests) {
      console.log(`---- Request ----\nURL: ${url.toString()}\n\n`);
    }

    // process handlers in order
    for (const { name, matcher: regex, handler, cleanUp } of this.handlers) {
      // need to create a new RegExp here due to side-effects of running .test
      if (new RegExp(regex).test(url.pathname)) {
        cleanUpResponse &&= cleanUp ?? true;
        connectionClose(res);
        if (this.debugRequests) {
          console.log(`Handler: ${name}`);
        }
        const next = await handler.call(this, url, req, res) ?? false;
        if (!next) { break; }
        if (this.debugRequests) {
          console.log('next handler');
        }
      }
    }

    if (!cleanUpResponse) { return; }

    if (!res.writableEnded) {
      res.end();
    }

    if (!res.destroyed) {
      res.destroy();
    }
  }

  getHandlers(): RequestHandler[] {
    return this.handlers.slice();
  }

  addHandler(
    name: string,
    pattern: string | RegExp,
    handler: RequestHandler['handler'],
    cleanUp = true
  ) {

    if (name === 'CORS') { 
      throw Error('CORS handler is reserved. Call "useCorsHandler" instead.'); 
    }

    const regex = new RegExp(pattern);
    this.handlers.push({ 
      name,
      matcher: regex,
      handler,
      cleanUp 
    });

  }

  getHandler(name: string): RequestHandler | undefined {
    return this.handlers.find(handler => handler.name === name);
  }

  removeHandler(name: string): RequestHandler | undefined {
    // CORS handler can be removed manually if necessary
    const foundHandlerIndex = this.handlers.findIndex(handler => handler.name === name);
    if (foundHandlerIndex === -1) { return; }

    return this.handlers.splice(foundHandlerIndex, 1)[0];
  }

  moveHandler(name: string, position: 'first' | 'last' = 'last') {
    const index = this.handlers.findIndex(handler => handler.name === name);
    if (index === -1) { return; }
    
    const [ handler ] = this.handlers.splice(index, 1);

    switch(position) {
    case 'first':
      this.handlers.unshift(handler);
      break;
    case 'last':
      this.handlers.push(handler);
      break;
    }
  }

  clearHandlers() {
    this.handlers = [];
    if (this.useCors) {
      this.useCorsHandler();
    }
  }

}
