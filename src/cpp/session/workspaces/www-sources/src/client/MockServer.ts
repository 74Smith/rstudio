import { createServer, IncomingMessage, Server, ServerResponse } from 'http';
import { AddressInfo } from 'net';

export type RequestHandler = (url: URL, req: IncomingMessage, res: ServerResponse) => Promise<void | boolean> 

const PORT = 65100;

export default class MockServer {
  port = PORT;
  server!: Server;

  // not a map -- use array to preserve order of handlers
  // string is the url path to match (regex)
  handlers: [ RegExp, RequestHandler ][] = [];

  constructor(port = PORT, listen = false) {
    this.setPort(port, listen);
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

    // process handlers in order
    for (const [ regex, handler ] of this.handlers) {
      // ned to create a new RegExp here due to side-effects of running .test
      if (new RegExp(regex).test(url.pathname)) {
        const next = await handler.call(this, url, req, res) ?? false;
        if (!next) { break; }
        // console.log('next handler');
      }
    }

    if (!res.writableEnded) {
      res.end();
    }

    if (!res.destroyed) {
      res.destroy();
    }
  }

  addHandler(pattern: string | RegExp, handler: RequestHandler) {

    const regex = new RegExp(pattern);
    this.handlers.push([ regex, handler ]);

  }

}
