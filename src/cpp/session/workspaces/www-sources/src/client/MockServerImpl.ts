import { ServerResponse } from 'http';
import MockServer from './MockServer';
import loadTestModels from './TestModelLoader';

import { IModel } from './Interface';
import { createReadStream } from 'fs';

const mockServer = new MockServer();

/*
---- Job launcher RPC ----
job_launcher_rpc/get_jobs
job_launcher_rpc/get_job

job_launcher_rpc/output_stream
job_launcher_rpc/status_stream
job_launcher_rpc/resource_utilization_stream
job_launcher_rpc/launch_session

update_session_launch_params

---- LauncherUI ----
job_launcher_rpc/get_info

---- Homepage Client ----
model
new_session_url
set_session_label
${[ suspend, shutdown, kill, ... ] }_sessions
*/

const corsHeaders = (res: ServerResponse) => {
  res.setHeader('Access-Control-Allow-Origin', '*');
  res.setHeader('Access-Control-Allow-Headers', '*');
  res.setHeader('Access-Control-Allow-Methods', '*');
};

let model: IModel;

// first add a CORS handler
mockServer.addHandler(/.*/g, (url, req, res) => {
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

mockServer.addHandler(/\/model/, (url, req, res) => {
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
      res.end(JSON.stringify(model));
    } else {
      // naive - stall for thirty seconds and then open the stream
      clearTimeout(modelTimerId);
      modelTimerId = setTimeout(() => {
        res.end(JSON.stringify(model));
      }, 30_000);

      sendModelNow = () => {
        clearTimeout(modelTimerId);
        res.end(JSON.stringify(model));
        sendModelNow = () => { /* do nothing */ };
      };
    }

  });
});

mockServer.addHandler(/\/new_session_url/, (url, req, res) => {
  return new Promise((resolve, reject) => {
    url;
    req;

    res.on('error', reject);

    res.on('close', () => {
      res.destroy();
      resolve();
    });

    res.setHeader('Content-Type', 'application/json');

    res.end(JSON.stringify({
      url: model.sessions[0].url,
      id: model.sessions[0].id,
      project_id: model?.empty_project_id 
    }));

  });
});

mockServer.addHandler(/\/new_session_url/, (url, req, res) => {
  return new Promise((resolve, reject) => {
    url;
    req;

    res.on('error', reject);

    res.on('close', () => {
      res.destroy();
      resolve();
    });

    res.setHeader('Content-Type', 'application/json');

    res.end(JSON.stringify({
      url: model.sessions[0].url,
      id: model.sessions[0].id,
      project_id: model?.empty_project_id 
    }));

  });
});

mockServer.addHandler(/\/set_session_label/, (url, req, res) => {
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
        const { label } = JSON.parse(payload);
        if (label) {
          model.sessions[0].label = label;
          model.sessions[0].display_name = label;
          res.writeHead(200);
          res.end();
          sendModelNow();
          resolve();
        } else {
          throw Error('label must not be blank');
        }
      } catch (err) {
        res.writeHead(400);
        res.end();
        resolve();
      }
    });

  });
});

mockServer.addHandler(/\/\w+_sessions/, (url, req, res) => {
  return new Promise((resolve, reject) => {
    url;
    req;

    res.on('error', reject);

    res.on('close', () => {
      res.destroy();
      resolve();
    });

    // we don't actually care about sessionIds in this simulator
    // const sessionIds = url.searchParams.get('sessionIds');
    const operation = /\/(\w+)_sessions/.exec(url.pathname);

    if (!operation) {
      res.writeHead(400);
      res.end();
      return;
    }

    res.writeHead(200);
    res.end();
    sendModelNow();
    return;


  });
});

mockServer.addHandler(/\/job_launcher_rpc\/get_jobs/, (url, req, res) => {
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
      jobs: model.jobs,
      result: true
    };

    res.end(JSON.stringify(payload));

  });
});

mockServer.addHandler(/\/job_launcher_rpc\/get_job/, (url, req, res) => {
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
      job: model.jobs[0],
      result: true
    };

    res.end(JSON.stringify(payload));

  });
});

mockServer.addHandler(/\/job_launcher_rpc\/get_info/, (url, req, res) => {
  return new Promise((resolve, reject) => {
    url;
    req;

    const readStream = createReadStream('./test_resources/launcher_get_info.json');
    readStream.on('error', reject);
    readStream.on('end', () => {
      res.destroy();
      resolve();
    });

    res.setHeader('Content-Type', 'application/json');
    readStream.pipe(res);

  });
});

// add a fallback
mockServer.addHandler(/.*/g, (url, req, res) => {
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

(async () => {
  model = (await loadTestModels([ './test_resources/launcher_kubernetes_model.json' ]))[0];
  await mockServer.listen();
  console.log(`listening on ${mockServer.port}`);
})();
