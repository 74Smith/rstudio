/*
 * SessionExpiration.test.ts
 *
 * Copyright (C) 2024 by Posit Software, PBC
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

import { createModel as modelFactory, createSession } from './DataFactories';
import { GetLastSeenResponse, SessionExpiration, SessionExpirationData } from './SessionExpiration';
import { Positron, VSCode } from './Workbenches';

function createModel() {
  const model = modelFactory();

  model.workbench_session_timeout_kill_hours = {
    [VSCode]: 0.5,
    [Positron]: 2
  };

  return model;
};

function mockFetch(sessionExpiration: SessionExpiration, data: GetLastSeenResponse) {
  sessionExpiration.fetchExpirations = jest.fn(async () => data);
};

function createLastSeen(username: string, timeouts: Record<string, string>): GetLastSeenResponse {
  return {
    success: true,
    timeouts: Object.entries(timeouts).map(
      ([ sessionId, lastSeen ]) => ({ sessionId, lastSeen, username })
    )
  };
};

const HOURS_TO_MS = 1000 * 60 * 60;

describe('get workbench timeout hours', () => {

  test('no model', () => {
    const sessionExpiration = new SessionExpiration('a', '');
    // empty map
    const timeoutHours = sessionExpiration.workbenchTimeoutHours();
    expect(timeoutHours).toBeInstanceOf(Map);
    expect(timeoutHours.size).toBe(0);
  });

  test('with model, model does not have workbench timeout kill', () => {
    const sessionExpiration = new SessionExpiration('a', '');
    sessionExpiration.model = modelFactory();
    // empty map
    const timeoutHours = sessionExpiration.workbenchTimeoutHours();
    expect(timeoutHours).toBeInstanceOf(Map);
    expect(timeoutHours.size).toBe(0);
  });

  test('with model, model has has workbench timeout kill', () => {
    const sessionExpiration = new SessionExpiration('a', '');
    sessionExpiration.model = createModel();
    // empty map
    const timeoutHours = sessionExpiration.workbenchTimeoutHours();
    expect(timeoutHours).toBeInstanceOf(Map);
    expect(timeoutHours.size).toBe(2);
    expect(timeoutHours.get(VSCode)).toBe(0.5 * HOURS_TO_MS);
    expect(timeoutHours.get(Positron)).toBe(2 * HOURS_TO_MS);
  });

});

describe('monitoring behavior', () => {

  test('no model', () => {
    const sessionExpiration = new SessionExpiration('a', '');

    const update = jest.fn();
    sessionExpiration.updateExpirations = update;
    sessionExpiration.monitorExpirations();

    expect(update).not.toHaveBeenCalled();
  });

  test('model with no sessions', () => {
    const sessionExpiration = new SessionExpiration('a', '');

    const model = createModel();
    sessionExpiration.model = model;

    const update = jest.fn();
    sessionExpiration.updateExpirations = update;
    sessionExpiration.monitorExpirations();

    expect(model.sessions.length).toBe(0);
    expect(update).not.toHaveBeenCalled();
  });

  test('model with no workbench expiration data', () => {
    const sessionExpiration = new SessionExpiration('a', '');

    const model = modelFactory();
    sessionExpiration.model = model;
    model.sessions = [ createSession(model) ]; 

    const update = jest.fn();
    sessionExpiration.updateExpirations = update;
    sessionExpiration.monitorExpirations();

    expect(sessionExpiration.workbenchTimeoutHours().size).toBe(0);
    expect(update).not.toHaveBeenCalled();
  });

  test('session workbench is not in timeout data', () => {
    const sessionExpiration = new SessionExpiration('a', '');

    const model = createModel();
    sessionExpiration.model = model;
    model.sessions = [ createSession(model) ]; 

    const update = jest.fn();
    sessionExpiration.updateExpirations = update;
    sessionExpiration.monitorExpirations();

    expect(sessionExpiration.workbenchTimeoutHours().size).toBe(2);
    expect(update).not.toHaveBeenCalled();
  });

  describe('session has no existing expiration data', () => {

    test('session is outside of timeout criteria', () => {
      const sessionExpiration = new SessionExpiration('a', '');

      const model = createModel();
      sessionExpiration.model = model;
      model.sessions = [ createSession(model) ]; 
      model.sessions[0].workbench = VSCode;

      const update = jest.fn();
      sessionExpiration.updateExpirations = update;
      sessionExpiration.monitorExpirations();

      expect(update).not.toHaveBeenCalled();
    });

    test('session is inside the percentage timeout criteria', () => {
      const sessionExpiration = new SessionExpiration('a', '');

      const model = createModel();
      sessionExpiration.model = model;
      model.sessions = [ createSession(model) ]; 
      // Positron has a 2 hour timeout, so 75% of that is 90 minutes
      model.sessions[0].created = Date.now() - (1000 * 60 * 91);
      model.sessions[0].workbench = Positron;

      const update = jest.fn();
      sessionExpiration.updateExpirations = update;
      sessionExpiration.monitorExpirations();

      expect(update).toHaveBeenCalledWith([ model.sessions[0].id ]);
    });

    test('session is inside the absolute (15 minute) timeout criteria', () => {
      const sessionExpiration = new SessionExpiration('a', '');

      // Artificially lower the timeout so 75% of that is less than 15 minutes
      const model = createModel();
      model.workbench_session_timeout_kill_hours![VSCode] = 0.25;

      sessionExpiration.model = model;
      model.sessions = [ createSession(model) ]; 
      model.sessions[0].created = Date.now() - (1000 * 60 * 16);
      model.sessions[0].workbench = VSCode;

      const update = jest.fn();
      sessionExpiration.updateExpirations = update;
      sessionExpiration.monitorExpirations();

      expect(update).toHaveBeenCalledWith([ model.sessions[0].id ]);
    });

  });

  describe('session has existing expiration data', () => {

    test('session is outside the (5 minute) monitoring threshold', () => {
      const sessionExpiration = new SessionExpiration('a', '');

      // Artificially lower the timeout so 75% of that is less than 15 minutes
      const model = createModel();
      const session = createSession(model);
      model.sessions = [ session ];

      session.workbench = VSCode;
      sessionExpiration.model = model;
      sessionExpiration.expirationData.set(session.id, { 
        sessionId: session.id,
        workbench: session.workbench,
        expirationTime: Date.now() + (1000 * 60 * 6),
        timeout: model.workbench_session_timeout_kill_hours![VSCode]! * HOURS_TO_MS
      });

      const update = jest.fn();
      sessionExpiration.updateExpirations = update;
      sessionExpiration.monitorExpirations();

      expect(update).not.toHaveBeenCalled();
    });

    test('session is inside the (5 minute) monitoring threshold', () => {
      const sessionExpiration = new SessionExpiration('a', '');

      // Artificially lower the timeout so 75% of that is less than 15 minutes
      const model = createModel();
      const session = createSession(model);
      model.sessions = [ session ];

      session.workbench = VSCode;
      sessionExpiration.model = model;
      sessionExpiration.expirationData.set(session.id, { 
        sessionId: session.id,
        workbench: session.workbench,
        expirationTime: Date.now() + (1000 * 60 * 4),
        timeout: model.workbench_session_timeout_kill_hours![VSCode]! * HOURS_TO_MS
      });

      const update = jest.fn();
      sessionExpiration.updateExpirations = update;
      sessionExpiration.monitorExpirations();

      expect(update).toHaveBeenCalledWith([ session.id ]);
    });

  });

});

describe('expiration update behavior', () => {

  test('no model returns early', async () => {
    const sessionExpiration = new SessionExpiration('a', '');

    const result = await sessionExpiration.updateExpirations([]); 
    expect(result).toBeUndefined();
  });

  test('no timeout kill data in model returns early', async () => {
    const sessionExpiration = new SessionExpiration('a', '');

    sessionExpiration.model = modelFactory();

    const result = await sessionExpiration.updateExpirations([]); 
    expect(result).toBeUndefined();
  });

  test('no keys in timeout kill data in model returns early', async () => {
    const sessionExpiration = new SessionExpiration('a', '');

    sessionExpiration.model = createModel();
    sessionExpiration.model.workbench_session_timeout_kill_hours = {};

    const result = await sessionExpiration.updateExpirations([]); 
    expect(result).toBeUndefined();
  });

  describe('start with no expirations', () => {

    test('no sessions in model returns empty map', async () => {
      const sessionExpiration = new SessionExpiration('a', '');

      const model = createModel();
      const session = createSession(model);
      mockFetch(sessionExpiration, createLastSeen(model.username, { [session.id]: '' }));

      session.workbench = VSCode;

      sessionExpiration.model = model;

      const result = await sessionExpiration.updateExpirations([]); 
      expect(result).not.toBeUndefined();
      if (result) {
        expect(result.size).toBe(0);
      }
    });

    test('sessions in model returns empty map', async () => {
      // this is effectively the same as above, since no timeouts means
      // all sessions will be ignored from monitoring
      const sessionExpiration = new SessionExpiration('a', '');

      const model = createModel();
      const session = createSession(model);
      model.sessions = [ session ];
      mockFetch(sessionExpiration, createLastSeen(model.username, { [session.id]: '' }));

      session.workbench = VSCode;

      sessionExpiration.model = model;

      const result = await sessionExpiration.updateExpirations([]); 
      expect(result).not.toBeUndefined();
      if (result) {
        expect(result.size).toBe(0);
      }
    });

  });

  describe('start with expirations', () => {

    test('no sessions in model is a no-op', async () => {
      // this should delete the expiration data from the expiration data handler
      const sessionExpiration = new SessionExpiration('a', '');

      const model = createModel();
      const session = createSession(model);
      mockFetch(sessionExpiration, createLastSeen(model.username, {}));
      sessionExpiration.expirationData.set(session.id, { 
        workbench: session.workbench,
        sessionId: session.id
      });

      session.workbench = VSCode;

      sessionExpiration.model = model;

      const result = await sessionExpiration.updateExpirations(model.sessions.map(s => s.id)); 
      expect(result).not.toBeUndefined();
      expect(sessionExpiration.expirationData.size).toBe(1);
    });

    test('session in model clears existing expiration if there is no lastSeen data', async () => {
      const sessionExpiration = new SessionExpiration('a', '');

      const model = createModel();
      const session = createSession(model);
      model.sessions = [ session ];
      mockFetch(sessionExpiration, createLastSeen(model.username, {}));
      sessionExpiration.expirationData.set(session.id, { 
        workbench: session.workbench,
        sessionId: session.id
      });

      session.workbench = VSCode;

      sessionExpiration.model = model;

      const result = await sessionExpiration.updateExpirations(model.sessions.map(s => s.id)); 
      expect(result).not.toBeUndefined();
      expect(sessionExpiration.expirationData.size).toBe(0);
    });

    test('session in model updates existing expiration if there is lastSeen data', async () => {
      const sessionExpiration = new SessionExpiration('a', '');

      const model = createModel();
      const session = createSession(model);
      model.sessions = [ session ];
      mockFetch(sessionExpiration, createLastSeen(model.username, { [session.id]: new Date().toISOString() }));
      sessionExpiration.expirationData.set(session.id, { 
        workbench: session.workbench,
        sessionId: session.id
      });

      session.workbench = VSCode;

      sessionExpiration.model = model;

      const result = await sessionExpiration.updateExpirations(model.sessions.map(s => s.id)); 
      expect(result).not.toBeUndefined();
      expect(sessionExpiration.expirationData.size).toBe(1);
      const expiration = sessionExpiration.expirationData.get(session.id);
      expect(expiration).toBeDefined();
      expect(expiration?.timeout).toBe(0.5 * HOURS_TO_MS);
      expect(expiration?.expirationTime).toBeGreaterThanOrEqual(0);
    });

  });

});

describe('diff expirations', () => {
   
  const expirations: SessionExpirationData[] = [ 
    { sessionId: 'a', workbench: VSCode },
    { sessionId: 'b', workbench: Positron } 
  ];
  
  test.each<{
    name: string
    expirations: SessionExpirationData[]
    sessionIds: string[]
    added: string[]
    removed: string[]
  }>([
    { 
      name: 'no expirations, no sessionIds',
      expirations: [],
      sessionIds: [],
      added: [],
      removed: []
    },
    { 
      name: 'no expirations, add sessionIds',
      expirations: [],
      sessionIds: [ 'a', 'b' ],
      added: [ 'a', 'b' ],
      removed: []
    },
    { 
      name: 'expirations, no sessionIds',
      expirations,
      sessionIds: [],
      added: [],
      removed: [ 'a', 'b' ]
    },
    { 
      name: 'expirations, same sessionIds',
      expirations,
      sessionIds: [ 'a', 'b' ],
      added: [],
      removed: []
    },
    { 
      name: 'expirations, all new sessionIds',
      expirations,
      sessionIds: [ 'c', 'd' ],
      added: [ 'c', 'd' ],
      removed: [ 'a', 'b' ]
    },
    { 
      name: 'expirations, add one, remove one',
      expirations,
      sessionIds: [ 'a', 'c' ],
      added: [ 'c' ],
      removed: [ 'b' ]
    }
  ])('$name', ({ expirations, sessionIds, added, removed }) => {

    const sessionExpiration = new SessionExpiration('a', '');
    for (const expiration of expirations) {
      sessionExpiration.expirationData.set(expiration.sessionId, expiration);
    }

    const result = sessionExpiration.diffExpirations(sessionIds);
    expect(result).toEqual({ added, removed });
  });

});
