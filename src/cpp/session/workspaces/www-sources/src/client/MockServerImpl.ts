import { ServerResponse } from 'http';
import MockServer from './MockServer';

import { createReadStream } from 'fs';
import { 
  createLaunchSpec,
  createModel,
  randHex 
} from './DataFactories';

const mockServer = new MockServer();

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

const model = createModel();
const SCOPE_PREFIX = randHex(5);
let launchSpec = createLaunchSpec();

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

    const id = randHex(8);

    res.end(JSON.stringify({
      url: `${url.protocol}://${url.host}/s/${SCOPE_PREFIX}${model.empty_project_id}${id}`,
      id,
      project_id: model.empty_project_id 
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

    const targetSessionId = url.searchParams.get('sessionId');

    if (!targetSessionId) {
      // no-op
      res.writeHead(200);
      res.end();
      resolve();
      return;
    }

    req.on('end', () => {
      try {
        const { label } = JSON.parse(payload);
        if (!label) { throw Error('label must not be blank'); }

        const existingSession = model.sessions.find(session => session.id.includes(targetSessionId));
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

    const sessionIdsString = url.searchParams.get('sessionIds');
    const operation = /\/(\w+)_sessions/.exec(url.pathname)?.[1];

    if (!operation || !sessionIdsString) {
      res.writeHead(200);
      res.end();
      resolve();
      return;
    }

    const sessionIds = sessionIdsString.split(',').map(str => str.trim());

    for (let s = model.sessions.length - 1; s >= 0; s--) {
      const session = model.sessions[s];
      if (!sessionIds.includes(session.id)) { continue; }

      switch (operation) {
      case 'shutdown':
      case 'kill':
        model.sessions.splice(s, 1);
        break;
      case 'suspend':
        session.activity_state = 'suspended';
        session.suspend_size = 65535;
        session.running = false;
        session.executing = false;
        session.last_state_updated = Date.now();
      }
    }

    res.writeHead(200);
    res.end();
    sendModelNow();
    resolve();
    return;

  });
});

mockServer.addHandler(/update_session_launch_params/, (url, req, res) => {
  return new Promise((resolve, reject) => {
    url;
    req;

    res.on('error', reject);

    res.on('close', () => {
      res.destroy();
      resolve();
    });

    res.writeHead(200);
    res.end();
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
  await mockServer.listen();
  console.log(`listening on ${mockServer.port}`);
})();
