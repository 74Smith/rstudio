/*
 * SessionExpiration.ts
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

import { IModel } from './Interface';
import { Evt } from './evt';

export interface SessionExpirationData {
  sessionId: string
  workbench?: string
  timeout?: number
  // no value means no expiration / do not calculate / skip monitoring
  expirationTime?: number
}

export interface SessionExpirationEvents {
  'updated-expirations': (data: Map<string, SessionExpirationData>) => void
  'removed-expirations': (data: Set<string>) => void
}

export type GetLastSeenResponseTimeout = {
  sessionId: string
  lastSeen: string
  username: string
}

export interface GetLastSeenResponse {
  success: boolean
  timeouts: GetLastSeenResponseTimeout[]
}

/*
 * this class is out here instead because its fetch logic is independent of the homepageClient,
 * and we need to separately store the session expiration data since it is not in the model.
 *
 * On every model refresh this information should not be reloaded for every loaded session
 * I'm not going to change the model definition to include this data either, since that does not
 * represent how we receive the data from the server.
 *
 * Model refreshes are allowed to prune the data map though, since that doesn't fetch
 *
 * The components can index into this data independently and append it to their own session data
 */
export class SessionExpiration extends Evt<SessionExpirationEvents> {

  expirationData = new Map<string, SessionExpirationData>();
  model?: IModel;
  timerId = -1;

  constructor(readonly csrfToken: string, readonly urlPrefix: string) {
    super();
    if (csrfToken) {
      this.csrfToken = csrfToken;
    } else {
      // Read the CSRF token from the document head
      const token = document.querySelector('meta[name="rs-csrf-token"]')?.getAttribute('content');
      if (token) { this.csrfToken = token; }
    }
  }

  async init() {
    this.monitorExpirations();
  }

  workbenchTimeoutHours() {
    const workbenchTimeoutHours = new Map<string, number>();
    if (!this.model?.workbench_session_timeout_kill_hours) { return workbenchTimeoutHours; }

    for (const workbench in this.model.workbench_session_timeout_kill_hours) {
      const value = this.model.workbench_session_timeout_kill_hours[workbench] * 1000 * 60 * 60; // to ms
      workbenchTimeoutHours.set(workbench, value);
    }

    return workbenchTimeoutHours;
  }

  monitorExpirations() {
    this.stopMonitoringExpirations();

    const now = Date.now();
    const needsUpdate = new Set<string>();
    const workbenchTimeoutHours = this.workbenchTimeoutHours();
    for (const session of this.model?.sessions || []) {
      const expiration = this.expirationData.get(session.id);
      if (!expiration) {
        // check whether the workbench is configured for expiration
        // and whether the creation time is recent enough to be monitored
        const workbenchTimeout = workbenchTimeoutHours.get(session.workbench);
        if (!workbenchTimeout) { continue; }

        const t15 = 1000 * 60 * 15;

        // if the session is 15 minutes away from the timeout, then it should be monitored
        // if session is older than 75 percent of the timeout, then it should be monitored
        if (now - session.created < Math.min(workbenchTimeout - t15, workbenchTimeout * 0.75)) { continue; }
        needsUpdate.add(session.id);
        continue;
      }

      if (!expiration.expirationTime) { continue; }

      const diff = expiration.expirationTime - now;
      if (diff < 1000 * 60 * 5) {
        needsUpdate.add(expiration.sessionId);
      }
    }

    if (needsUpdate.size) {
      this.updateExpirations(Array.from(needsUpdate));
    }  

    this.timerId = window.setTimeout(() => {
      this.monitorExpirations();
    }, 1000 * 60 * 1);

  }

  stopMonitoringExpirations() {
    window.clearTimeout(this.timerId);
  }

  async fetchExpirations(username: string, sessionIds: string[]) {
    const result = await fetch(`${this.urlPrefix}../../../get_last_seen`, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json',
        'X-RS-CSRF-Token': this.csrfToken
      },
      body: JSON.stringify({
        method: 'get_last_seen',
        kwparams: {
          username,
          sessionIds
        }
      })
    });

    const json = await result.json();
    return json as GetLastSeenResponse;
  }

  async updateExpirations(sessionIds: string[]) {
    if (!this.model) { return; }
    if (!this.model.workbench_session_timeout_kill_hours) { return; }
    if (!Object.keys(this.model.workbench_session_timeout_kill_hours).length) { return; }

    try {
      // quick-access map for workbench timeouts
      const workbenchTimeoutHours = new Map<string, number>();
      for (const workbench in this.model.workbench_session_timeout_kill_hours) {
        const value = this.model.workbench_session_timeout_kill_hours[workbench];
        workbenchTimeoutHours.set(workbench, value);
      }

      // set up response - ids are full ids and need to be pared back down to short ids
      const timeoutData = await this.fetchExpirations(this.model.username, sessionIds); 
      const timeoutUpdates = new Map<string, GetLastSeenResponseTimeout>();
      for (const timeout of timeoutData.timeouts) {
        const sessionId = timeout.sessionId.slice(-8);
        timeout.sessionId = sessionId;
        timeoutUpdates.set(sessionId, timeout);
      }

      // check model sessions against the timeout data
      for (const session of this.model.sessions) {
        const update = timeoutUpdates.get(session.id);

        // sessions that have no information should not be monitored
        if (!update?.lastSeen) {
          this.expirationData.delete(session.id);
          continue;
        }

        const timeoutHours = workbenchTimeoutHours.get(session.workbench);
        // ignore workbenches that are not in the model or not configured for expiration
        if (!timeoutHours) {
          this.expirationData.delete(session.id);
          continue;
        }

        const lastSeen = Date.parse(update.lastSeen).valueOf();

        const timeout = timeoutHours * 1000 * 60 * 60; // to ms
        const expiration = lastSeen + timeout;

        this.expirationData.set(session.id, {
          sessionId: session.id,
          workbench: session.workbench,
          timeout: timeout,
          expirationTime: expiration
        });
      }

      this.fire('updated-expirations', new Map(this.expirationData));
    } catch (e) {
      console.error(e);
    }
    return this.expirationData;
  }

  diffExpirations(sessionIds: string[]) {
    // figure out what the difference is between the current list and sessionIds
    const ids = new Set(sessionIds);
    const removed = new Set<string>();
    const added = new Set<string>();

    for (const id of this.expirationData.keys()) {
      if (!ids.has(id)) {
        removed.add(id);
      }
    }
    for (const id of ids) {
      if (!this.expirationData.has(id)) {
        added.add(id);
      }
    }
    return { added: Array.from(added), removed: Array.from(removed) };
  }

  async applyDiff({ added, removed }: { added: string[], removed: string[] }) {
    this.removeExpirations(removed);
    if (!added.length) { return; }
    await this.updateExpirations(added);
  }

  removeExpirations(sessionIds: string[]) {
    if (!sessionIds.length) { return; }

    const removed = new Set<string>();
    for (const sessionId of sessionIds) {
      if (this.expirationData.delete(sessionId)) {
        removed.add(sessionId);
      }
    }

    this.fire('removed-expirations', removed);
    return removed;
  }

  get(sessionId: string) {
    return this.expirationData.get(sessionId);
  }
}
