import { IModel } from './Interface';
import { Evt } from './evt';


export interface SessionExpirationData {
  sessionId: string

  // no value means no expiration / do not calculate / skip monitoring
  expirationTime?: number
}

export interface SessionExpirationEvents {
  'updated-expirations': (data: Map<string, SessionExpirationData>) => void
  'removed-expirations': (data: Set<string>) => void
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
    // do nothing
    this.monitorExpirations();
  }

  monitorExpirations() {
    this.stopMonitoringExpirations();

    const now = Date.now();
    const needsUpdate = new Set<string>();
    for (const { sessionId, expirationTime } of this.expirationData.values()) {
      if (!expirationTime) { continue; }
      const diff = expirationTime - now;
      if (0 < diff && diff < 1000 * 60 * 5) {
        needsUpdate.add(sessionId);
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

  async updateExpirations(sessionIds: string[]) {
    /*
     * TODO: fetch expiration data for session ids, or all ids if array is empty
     */

    if (!sessionIds.length) {
      // pretend we have an API call for this by loading the model and
      // using the session ids from there
      const model = await fetch(`${this.urlPrefix}model?timestamp=0`);
      const modelData = await model.json() as IModel;

      const sessions = new Set(modelData.sessions);
      for (const { id: sessionId } of sessions) {
        const data = this.expirationData.get(sessionId) || { sessionId };
        data.expirationTime = Date.now() + Math.random() * 1000 * 60 * 15;
        this.expirationData.set(sessionId, { ...data });
      }
    }
    else {
      // invent some data
      for (const sessionId of sessionIds) {
        const data = this.expirationData.get(sessionId) || { sessionId };
        data.expirationTime = Date.now() + Math.random() * 1000 * 60 * 15;
        this.expirationData.set(sessionId, { ...data });
      }
    }

    this.fire('updated-expirations', new Map(this.expirationData));
    return this.expirationData;
  }

  diffExpirations(sessionIds: string[]) {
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
