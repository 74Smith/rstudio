import { ServerResponse } from 'http';
import MockServer from './MockServer';

import { 
  createJob,
  createLaunchSpec,
  createModel,
  createSession,
  randHex 
} from './DataFactories';
import { IModel } from './Interface';

/*
---- Job launcher RPC ----
✓ job_launcher_rpc/get_jobs
✓ job_launcher_rpc/get_job
job_launcher_rpc/launch_session

job_launcher_rpc/output_stream
job_launcher_rpc/status_stream
job_launcher_rpc/resource_utilization_stream

✓ update_session_launch_params

---- LauncherUI ----
✓ job_launcher_rpc/get_info

---- Homepage Client ----
✓ model
✓ new_session_url
✓ set_session_label
✓ ${[ suspend, shutdown, kill, ... ] }_sessions
*/

const corsHeaders = (res: ServerResponse) => {
  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Headers', '*');
  res.setHeader('Access-Control-Allow-Methods', '*');
};

const SCOPE_PREFIX = randHex(5);

const stringifyModel = (model: IModel): string => {
  // return the model, but remove all session.jobs arrays
  const result = { ...model };
  for (let s = 0; s < model.sessions.length; s++) {
    result.sessions[s] = { ...model.sessions[s] };
    result.sessions[s].jobs = [];
  }

  return JSON.stringify(result);
};


export class MockServerImpl extends MockServer {

  public model = createModel();
  public launchSpec = createLaunchSpec();

  constructor(port?: number, listen?: boolean) {
    super(port, listen);

    // first add a CORS handler
    this.addHandler(/.*/g, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', err => {
          console.error(err);
          reject(err);
        });

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        corsHeaders(res);

        if (req.method !== 'OPTIONS') {
          // pass on to the next handler
          resolve(true);
        } else {
          res.writeHead(204);
          res.end();
        }

      });
    });

    let modelTimerId: ReturnType<typeof setTimeout>;
    let sendModelNow = () => { /* do nothing */ };

    this.addHandler(/\/model/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        const timestamp = Number(url.searchParams.get('timestamp') || '0');

        res.setHeader('Content-Type', 'application/json');
        if (!timestamp) {
          res.end(stringifyModel(this.model));
        } else {
          // naive - stall for thirty seconds and then open the stream
          clearTimeout(modelTimerId);
          modelTimerId = setTimeout(() => {
            res.end(stringifyModel(this.model));
          }, 30_000);

          sendModelNow = () => {
            clearTimeout(modelTimerId);
            res.end(stringifyModel(this.model));
            sendModelNow = () => { /* do nothing */ };
          };
        }

      });
    });

    this.addHandler(/\/new_session_url/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        res.setHeader('Content-Type', 'application/json');

        const id = randHex(8);

        res.end(JSON.stringify({
          url: `${url.protocol}://${url.host}/s/${SCOPE_PREFIX}${this.model.empty_project_id}${id}`,
          id,
          project_id: this.model.empty_project_id 
        }));

      });
    });

    this.addHandler(/\/set_session_label/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        let payload = '';

        req.on('data', (chunk: Buffer) => {
          payload += chunk.toString('utf8');
        });

        const targetSessionId = url.searchParams.get('sessionId');

        if (!targetSessionId) {
          // no-op
          res.writeHead(200);
          res.end();
        } else {
          req.on('end', () => {
            try {
              const { label } = JSON.parse(payload);
              if (!label) { throw Error('label must not be blank'); }

              const existingSession = this.model.sessions.find(session => session.id.includes(targetSessionId));
              if (!existingSession) { throw Error('session not found'); }

              existingSession.label = label;
              existingSession.display_name = label;
              res.writeHead(200);
              res.end();
              sendModelNow();
              resolve();
            } catch (err) {
              // no-op
              res.writeHead(200);
              res.end();
              resolve();
            }
          });
        }

      });
    });

    this.addHandler(/\/\w+_sessions/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        const sessionIdsString = url.searchParams.get('sessionIds');
        const operation = /\/(\w+)_sessions/.exec(url.pathname)?.[1];

        if (!operation || !sessionIdsString) {
          res.writeHead(200);
          res.end();
        } else {

          const sessionIds = sessionIdsString.split(',').map(str => str.trim());

          for (let s = this.model.sessions.length - 1; s >= 0; s--) {
            const session = this.model.sessions[s];
            if (!sessionIds.includes(session.id)) { continue; }

            switch (operation) {
            case 'shutdown':
            case 'kill':
              this.model.sessions.splice(s, 1);
              break;
            case 'suspend':
              session.activity_state = 'suspended';
              session.suspend_size = 65535;
              session.running = false;
              session.executing = false;
              session.last_state_updated = Date.now();

              session.jobs[0].status = 'Finished';
              session.jobs[0].exitCode = 0;
              session.jobs[0].lastUpdateTime = new Date().toISOString();
            }
          }

          res.writeHead(200);
          res.end();
        }

      });
    });

    this.addHandler(/update_session_launch_params/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        let payload = '';

        req.on('data', (chunk: Buffer) => {
          payload += chunk.toString('utf8');
        });

        req.on('end', () => {
          try {
            const { launch_parameters } = JSON.parse(payload);
            this.launchSpec = launch_parameters;
            res.writeHead(200);
            res.end();
          } catch (err) {
            reject(err);
          }
        });

      });
    });

    this.addHandler(/job_launcher_rpc\/launch_session/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        let payload = '';

        req.on('data', (chunk: Buffer) => {
          payload += chunk.toString('utf8');
        });

        req.on('end', () => {
          try {
            const { 
              kwparams,
              method 
            }: {
              kwparams: { 
                launch_parameters: LaunchSpec,
                session_url: string,
                username: string
              },
              method: string
            } = JSON.parse(payload);
            if (method === 'launch_session') {

              const { launch_parameters: launchSpec } = kwparams;

              const existingSession = this.model.sessions.find(session => session.url === kwparams.session_url);

              const session = existingSession || createSession();

              const job = createJob(session);
              job.container = { image: launchSpec.container_image };

              this.model.jobs.unshift(job);
              session.jobs.unshift(job);

              session.launch_parameters = launchSpec;
              session.url = kwparams.session_url;

              session.activity_state = 'running';
              session.suspend_size = 1_048_576;
              session.running = false;
              session.executing = false;
              session.last_state_updated = Date.now();

              this.model.sessions.push(session);
            }
            res.writeHead(200);
            res.end(JSON.stringify({ result: true }));
          } catch (err) {
            reject(err);
          }
        });


      });
    });

    this.addHandler(/\/job_launcher_rpc\/get_jobs/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        res.setHeader('Content-Type', 'application/json');

        const payload = {
          jobs: this.model.jobs,
          result: true
        };

        res.end(JSON.stringify(payload));

      });
    });

    this.addHandler(/\/job_launcher_rpc\/get_job/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        let payload = '';

        req.on('data', (chunk: Buffer) => {
          payload += chunk.toString('utf8');
        });

        req.on('end', () => {
          try {
            const { params }: { params: string[] } = JSON.parse(payload);
            const [ jobId ] = params;

            if (!jobId) {
              res.writeHead(400);
              res.end();
              return;
            }

            const job = this.model.jobs.find(job => job.id === jobId);

            res.writeHead(200);
            res.setHeader('Content-Type', 'application/json');
            res.end(JSON.stringify({
              job,
              result: true
            }));
          } catch (err) {
            reject(err);
          }
        });

      });
    });

    this.addHandler(/\/job_launcher_rpc\/get_info/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('end', () => {
          res.destroy();
          resolve();
        });

        res.setHeader('Content-Type', 'application/json');
        res.end(JSON.stringify(createLaunchSpec()));

      });
    });

    // add a fallback
    this.addHandler(/.*/g, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', err => {
          console.error(err);
          reject(err);
        });

        res.on('close', () => {
          console.log(`handled request for ${url.pathname}`);
          res.destroy();
          resolve();
        });

        res.setHeader('Content-Type', 'application/json');

        const payload = JSON.stringify({});

        res.write(payload);
        res.end();

      });
    });
  }
}

(async () => {
  const mockServer = new MockServerImpl();
  await mockServer.listen();
  console.log(`listening on ${mockServer.port}`);
})();

