import { createServer, IncomingMessage, Server, ServerResponse } from 'http';
import { AddressInfo } from 'net';

export type RequestHandler = (url: URL, req: IncomingMessage, res: ServerResponse) => Promise<void | boolean> 

const PORT = 65100;

const corsHeaders = (res: ServerResponse) => {
  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Headers', '*');
  res.setHeader('Access-Control-Allow-Methods', '*');
};

export default class MockServer {
  port = PORT;
  server!: Server;

  // not a map -- use array to preserve order of handlers
  // string is the url path to match (regex)
  handlers: [ RegExp, RequestHandler, boolean ][] = [];

  constructor(port = PORT, listen = false, useCors = true) {
    this.setPort(port, listen);

    if  (useCors) {
      // first add a CORS handler
      this.addHandler(/.*/g, (url, req, res) => {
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

            res.writeHead(204);
            res.end();
          }

        });
      });
    }
  }

  async setPort(port: number, listen = false) {
    if (this.server) {
      this.server.close();
    }
    this.port = port;
    this.server = createServer((req, res) => {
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
    return new Promise<void>((resolve, reject) => {
      this.server.close(err => {
        if (err) { reject(err); return; }
        resolve();
      }); 
    });
  }

  async handleRequest(req: IncomingMessage, res: ServerResponse): Promise<void> {
    if (!req.url) { return; }

    const address = this.server.address() as AddressInfo;
    const url = new URL(`http://localhost:${address.port}${req.url}`);

    let cleanUpResponse = true;

    // process handlers in order
    for (const [ regex, handler, cleanUp ] of this.handlers) {
      // need to create a new RegExp here due to side-effects of running .test
      if (new RegExp(regex).test(url.pathname)) {
        cleanUpResponse &&= cleanUp;
        const next = await handler.call(this, url, req, res) ?? false;
        if (!next) { break; }
        // console.log('next handler');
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

  addHandler(pattern: string | RegExp, handler: RequestHandler, cleanUp = true) {

    const regex = new RegExp(pattern);
    this.handlers.push([ regex, handler, cleanUp ]);

  }

}
