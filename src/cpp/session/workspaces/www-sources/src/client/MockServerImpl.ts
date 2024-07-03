/*
 * MockServerImpl.ts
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

import { ServerResponse } from 'http';
import MockServer, { connectionKeepAlive, MockServerParams } from './MockServer';

import { 
  createJob,
  createLaunchSpec,
  createModel,
  createSession,
  parseSessionUrl,
  randHex 
} from './DataFactories';
import { 
  IJob, 
  IJobOutput, 
  IJobResourceUtilization, 
  IJobStatusUpdate, 
  IModel,
  ISession,
  JSONPrimitive
} from './Interface';
import { LaunchSpec } from 'launcher/LauncherModel';

/*
---- Job launcher RPC ----
✓ job_launcher_rpc/get_jobs
✓ job_launcher_rpc/get_job
✓ job_launcher_rpc/launch_session

✓ job_launcher_rpc/output_stream
✓ job_launcher_rpc/status_stream
✓ job_launcher_rpc/resource_utilization_stream

✓ update_session_launch_params

---- LauncherUI ----
✓ job_launcher_rpc/get_info

---- Homepage Client ----
✓ model
✓ new_session_url
✓ set_session_label
✓ ${[ suspend, shutdown, kill, ... ] }_sessions
*/

export const SCOPE_PREFIX = randHex(5);

const stringifyModel = (model: IModel): string => {
  // return the model, but remove all session.jobs arrays
  const result = JSON.parse(JSON.stringify(model));
  for (let s = 0; s < result.sessions.length; s++) {
    delete (result.sessions[s] as JSONPrimitive).jobs;
  }

  return JSON.stringify(result);
};

const jobsFromConstraints = (model: IModel, streamParams: StreamParams): IJob[] => {
  const { jobs: jobIds, sessions: sessionIds } = streamParams;
  const allJobs = jobIds.includes('*');
  const allSessions = sessionIds.includes('');
  let jobs: IJob[] = allSessions && allJobs ? model.jobs : [];

  // if there are sessionIds, then build jobs list from session jobs
  for (const sessionId of sessionIds) {
    const existingSession = model.sessions.find(session => session.id === sessionId);
    if (!existingSession) { continue; }

    Array.prototype.push.apply(jobs, existingSession.jobs);
  }

  // narrow down job selection
  if (!allJobs && jobIds.length) {
    jobs = jobs.filter(job => jobIds.includes(job.id));
  }

  return jobs;
};

type StreamParams = {
  sessions: string[],
  jobs: string[]
};

export class MockServerImpl extends MockServer {

  public model = createModel();
  public launchSpec = createLaunchSpec();

  private jobStatusParams: StreamParams = { sessions: [], jobs: [] };

  private jobOutputParams: StreamParams = { sessions: [], jobs: [] };

  private jobResourceParams: StreamParams = { sessions: [], jobs: [] };

  private operationDelay = 1; // delay in seconds for performSessionOperation reply
  private operationDelayTimerId!: ReturnType<typeof setTimeout>;

  private launchDelay = 1; // delay in seconds for launch transition from pending to running
  private launchDelayTimerId!: ReturnType<typeof setTimeout>;

  private modelResponse?: ServerResponse;
  private modelTimerId!: ReturnType<typeof setTimeout>;
  public sendModelNow = async (model?: IModel) => { model; /* do nothing */ };
  private shouldSendModelNow = false;

  public sendJobStatusUpdate = async (payload: IJobStatusUpdate): Promise<void> => { payload; /* do nothing */ };
  private jobStatusResponse?: ServerResponse;

  public sendJobOutputUpdate = async (payload: IJobOutput): Promise<void> => { payload; /* do nothing */ };
  private jobOutputResponse?: ServerResponse;

  public sendJobResourceUtilizationUpdate = async (payload: IJobResourceUtilization): Promise<void> => { payload; /* do nothing */ };
  private jobResourceUtilizationResponse?: ServerResponse;


  constructor({ 
    operationDelay = 1,
    launchDelay = 1,
    ...rest
  }: MockServerParams = {}) {
    super(rest);

    this.operationDelay = operationDelay ?? 1;
    this.launchDelay = launchDelay ?? 1;

    this.addHandler('model', /\/model/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          this.shouldSendModelNow = false;
          res.destroy();
        });

        const timestamp = Number(url.searchParams.get('timestamp') || '0');
        const thisModel = this.model;

        this.model.timestamp = Date.now();

        res.setHeader('Content-Type', 'application/json');

        this.modelResponse?.end();
        this.modelResponse = res;
        clearTimeout(this.modelTimerId);

        if (!timestamp || this.shouldSendModelNow) {
          res.end(stringifyModel(this.model));
        } else {
          // naive - stall for thirty seconds and then open the stream
          this.modelTimerId = setTimeout(() => {
            res.end(stringifyModel(this.model));
          }, 30_000);

          this.sendModelNow = (model = thisModel) => {
            this.shouldSendModelNow = true;
            return new Promise(resolve => {
              clearTimeout(this.modelTimerId);
              this.sendModelNow = async (model?: IModel) => { model; /* do nothing */ };
              res.end(stringifyModel(model), () => { resolve(); });
            });
          };

        }

        resolve();

      });
    }, false);

    this.addHandler('new session url', /\/new_session_url/, (url, req, res) => {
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
          url: `${url.protocol}//${url.host}/s/${SCOPE_PREFIX}${this.model.empty_project_id}${id}`,
          id,
          project_id: this.model.empty_project_id 
        }));

      });
    });

    this.addHandler('load vscode state', /\/load_vsode_state/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        res.setHeader('Content-Type', 'application/json');
        res.end(JSON.stringify({}));
      });

    });

    this.addHandler('set session label', /\/set_session_label/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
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
              this.sendModelNow();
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

    // performSessionOperation
    this.addHandler('perform session operation', /\/\w+_sessions/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        let statusUpdate: IJobStatusUpdate | undefined;

        res.on('close', () => {
          res.destroy();
        });

        const sessionIdsString = url.searchParams.get('sessionIds');
        const operation = /\/(\w+)_sessions/.exec(url.pathname)?.[1];

        // resolve instantly, then perform the update to the model
        // this prevents an order of operations issue with the client,
        // especially because the mock server responds so quickly
        res.writeHead(200);
        res.end();
        resolve();

        if (operation && sessionIdsString) {
          const reply = () => {
            const sessionIds = sessionIdsString.split(',').map(str => str.trim());

            for (let s = this.model.sessions.length - 1; s >= 0; s--) {
              const session = this.model.sessions[s];
              if (!sessionIds.includes(session.id)) { continue; }

              switch (operation) {
              case 'shutdown':
              case 'kill':
              {
                this.model.sessions.splice(s, 1);

                const job = session.jobs[0];
                if (!job) { break; }

                job.status = 'Finished';
                job.exitCode = 0;
                job.lastUpdateTime = new Date().toISOString();

                statusUpdate = { jobId: job.id, status: job.status };
                break;
              }
              case 'suspend':
              {
                session.activity_state = 'suspended';
                session.suspend_size = 1_048_576;
                session.running = false;
                session.executing = false;
                session.last_state_updated = Date.now();

                const job = session.jobs[0];
                if (!job) { break; }

                job.status = 'Finished';
                job.exitCode = 0;
                job.lastUpdateTime = new Date().toISOString();

                statusUpdate = { jobId: job.id, status: job.status };
                break;
              }
              }
            }

            if (statusUpdate) {
              this.sendJobStatusUpdate(statusUpdate);
            }

            this.sendModelNow();
          };

          if (!this.operationDelay) {
            reply();
          } else {
            this.operationDelayTimerId = setTimeout(() => {
              reply();
            }, this.operationDelay * 1000);
          }
        }

      });
    });

    this.addHandler('update session launch params', /update_session_launch_params/, (url, req, res) => {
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

    this.addHandler('launch session', /job_launcher_rpc\/launch_session/, (url, req, res) => {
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

            res.writeHead(200);
            res.end(JSON.stringify({ result: true }));

            if (method === 'launch_session') {
              const { launch_parameters: launchSpec } = kwparams;

              const existingSession = this.model.sessions.find(session => session.url === kwparams.session_url);

              const session = existingSession || createSession();

              session.launch_parameters = launchSpec;
              session.url = kwparams.session_url;

              // parse url for sessionId
              const { sessionId = session.id, projectId = this.model.empty_project_id } = parseSessionUrl(kwparams.session_url);
              session.id = sessionId;
              session.project_id = projectId;

              session.activity_state = this.launchDelay ? 'pending' : 'running';
              session.suspend_size = 1_048_576;
              session.running = !this.launchDelay;
              session.executing = false;
              session.last_state_updated = Date.now();

              const job = createJob(session);
              job.container = { image: launchSpec.container_image };
              job.status = this.launchDelay ? 'Pending' : 'Running';

              this.model.jobs.unshift(job);
              session.jobs.unshift(job);

              if (!existingSession) {
                this.model.sessions.push(session);
              }

              // update the job/session after launchDelay
              if (this.launchDelay && this.onLaunchSession(session)) {
                this.launchDelayTimerId = setTimeout(() => {
                  job.status = 'Running';
                  session.activity_state = 'running';
                  session.running = true;
                  this.sendJobStatusUpdate({ jobId: job.id,  status: job.status });
                }, this.launchDelay * 1000);
              }
            }
          } catch (err) {
            reject(err);
          }
        });

        this.sendModelNow();

      });
    });

    this.addHandler('get jobs', /\/job_launcher_rpc\/get_jobs/, (url, req, res) => {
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

          res.setHeader('Content-Type', 'application/json');

          try {
            const { kwparams }: { kwparams: { statuses: string[], tags: string[] } } = JSON.parse(payload);
            const { statuses = [], tags = [] } = kwparams;
            
            let jobs = this.model.jobs;
            if (statuses.length || tags.length) {
              jobs = this.model.jobs.filter(job => {
                let hasTag = false;
                for (const tag of tags) {
                  hasTag = job.tags.includes(tag);
                  if (hasTag) { break; }
                }
                return (!statuses.length || statuses.includes(job.status)) && hasTag;
              });
            }

            res.end(JSON.stringify({ jobs, result: true }));

          } catch (err) {
            // no-op
            res.end(JSON.stringify({ jobs: [], result: true }));
          }
        });

      });
    });

    this.addHandler('get job', /\/job_launcher_rpc\/get_job/, (url, req, res) => {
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

    this.addHandler('get info', /\/job_launcher_rpc\/get_info/, (url, req, res) => {
      return new Promise((resolve, reject) => {
        url;
        req;

        res.on('error', reject);

        res.on('close', () => {
          res.destroy();
          resolve();
        });

        res.setHeader('Content-Type', 'application/json');
        res.end(JSON.stringify(createLaunchSpec()));

      });
    });

    this.addHandler('streams', /\/job_launcher_rpc\/(output|status|resource_utilization)_stream/, (url, req, res) => {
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
            const { method, params }: { method: string, params: string[] } = JSON.parse(payload);

            if (![ 'output_stream', 'status_stream', 'resource_utilization_stream' ].includes(method)) {
              res.writeHead(200);
              res.end();
              return;
            }

            const [ sessionIdsString = '', jobIdsString = '*' ] = params;
            const sessionIds = sessionIdsString.split(',').map(str => str.trim());
            const jobIds = jobIdsString.split(',').map(str => str.trim());

            connectionKeepAlive(res);
            res.setHeader('Content-Type', 'application/json');

            res.writeHead(200);

            const setUpdateFunction = <T extends IJobStatusUpdate | IJobOutput | IJobResourceUtilization>(res: ServerResponse, params: StreamParams) => {
              return (payload: T) => {
                return new Promise<void>(resolve => {
                  const jobs = jobsFromConstraints(this.model, params);
                  if (jobs.map(job => job.id).includes(payload.jobId)) {
                    res.write(JSON.stringify(payload) + '\n', () => { resolve(); });
                  }
                });
              };
            };

            switch(method) {
            case 'status_stream':
            {
              this.jobStatusParams = {
                sessions: sessionIds,
                jobs: jobIds
              };

              this.jobStatusResponse?.end();
              this.jobStatusResponse = res;

              this.sendJobStatusUpdate = setUpdateFunction<IJobStatusUpdate>(res, this.jobStatusParams);
              break;
            }
            case 'output_stream':
            {
              this.jobOutputParams = {
                sessions: sessionIds,
                jobs: jobIds
              };

              this.jobOutputResponse?.end();
              this.jobOutputResponse = res;

              this.sendJobOutputUpdate = setUpdateFunction<IJobOutput>(res, this.jobOutputParams);

              for (const jobId of jobIds) {
                this.sendJobOutputUpdate({
                  jobId,
                  output: 'Listener bound\n',
                  outputType: 'mixed'
                });
              }
              break;
            }
            case 'resource_utilization_stream':
            {
              this.jobResourceParams = {
                sessions: sessionIds,
                jobs: jobIds
              };

              this.jobResourceUtilizationResponse?.end();
              this.jobResourceUtilizationResponse = res;

              this.sendJobResourceUtilizationUpdate = setUpdateFunction<IJobResourceUtilization>(res, this.jobResourceParams);

              for (const jobId of jobIds) {
                this.sendJobResourceUtilizationUpdate({
                  jobId,
                  cpuPercent: 10,
                  cpuTime: 10,
                  residentMemory: 65535,
                  virtualMemory: 65535
                });
              }
              break;
            }
            }

            resolve();

          } catch (err) {
            this.sendJobStatusUpdate = async (payload: IJobStatusUpdate) => { payload; /* do nothing */ };
            res.writeHead(200);
            res.end();
          }
        });

      });
    }, false);

    // add a fallback
    this.addHandler('fallback', /.*/g, (url, req, res) => {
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

  // modify the new session before the launch function returns
  // return false to cancel any session delay logic
  public onLaunchSession(session: ISession): boolean { session; return true; }

  close(): Promise<void> {
    // clean up all long polls and open streams
    this.sendModelNow = async () => { /* do nothing */ };
    this.sendJobStatusUpdate = async () => { /* do nothing */ };
    this.sendJobOutputUpdate = async () => { /* do nothing */ };
    this.sendJobResourceUtilizationUpdate = async () => { /* do nothing */ };

    clearTimeout(this.modelTimerId);
    clearTimeout(this.operationDelayTimerId);
    clearTimeout(this.launchDelayTimerId);
    this.modelResponse?.end();
    this.jobStatusResponse?.end();
    this.jobOutputResponse?.end();
    this.jobResourceUtilizationResponse?.end();

    return super.close();
  }
}

/*
(async () => {
  const mockServer = new MockServerImpl();
  await mockServer.listen();
  console.log(`listening on ${mockServer.port}`);
})();
*/
