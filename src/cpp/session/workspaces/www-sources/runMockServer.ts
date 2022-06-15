import { MockServerImpl } from './src/client/MockServerImpl';

(async () => {
  const mockServer = new MockServerImpl({ listen: true });
  console.log(`listening on ${mockServer.port}`);
})();
