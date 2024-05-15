import { OAuthClient } from 'launcher/LauncherModel';
import { Deferred } from '../client/Deferred';
import { Evt } from '../client/evt';

export interface CredentialEvents<T> {
  'error': (error: string) => void
  'credentials': (instances: T[]) => void
  'end-sign-in': (instance: T, authenticated?: boolean) => void
  'start-sign-in': (instance: T) => void
}

type CanAuthenticate = {
  oauth_client?: OAuthClient
  authenticated: boolean
}

export function canAuthenticate(credential: unknown): credential is CanAuthenticate {
  return (typeof credential === 'object' && 
          credential !== null &&
          Object.hasOwn(credential, 'oauth_client'));
}

export class Credential<T extends string | CanAuthenticate> extends Evt<CredentialEvents<T>> {
  // Store the last Credential instance select, if any, as the default.
  storageKey: string;
  defaultCredential: string | null;
  csrfToken?: string;
  credentials: T[] = [];

  protected fetchedCredentials = false;

  pendingSignIns = new Map<string, Deferred<string>>();

  urlPrefix = '../../../';

  constructor(storageKey: string) {
    super();
    this.storageKey = storageKey;
    this.defaultCredential = window.localStorage.getItem(storageKey);

    const token = document.querySelector('meta[name="rs-csrf-token"]')?.getAttribute('content');
    if (token) { this.csrfToken = token; }
  }

  async init() {
    if (!this.fetchedCredentials) {
      try {
        this.credentials = await this.fetchCredentials();
        this.fetchedCredentials = true;
        this.fire('credentials', this.credentials);
      } catch (err) {
        this.fire('error', (err as Error).message);
      }
    }
  }

  getDefaultCredential() {
    return this.defaultCredential;
  }

  setDefaultCredential(url: string) {
    this.defaultCredential = url;
    window.localStorage.setItem(this.storageKey, url);
  }

  /**
   * Populates available Credential instances.
   */
  async fetchCredentials(): Promise<T[]> { return []; }

  async signIn(targetCredential: string) {
    if (!targetCredential) { return; }
    if (!this.credentials.length) { return; }
    if (!canAuthenticate(this.credentials[0])) { return; }

    let pending = this.pendingSignIns.get(targetCredential);
    if (pending) { return pending; }

    const instanceIndex = this.credentials.findIndex(instance => { 
      if (typeof instance === 'string') {
        return instance === targetCredential;
      } else if (typeof instance === 'object' && 'url' in instance) {
        return instance.url === targetCredential;
      }
    });
    if (instanceIndex === -1) { return; }

    const instance = this.credentials[instanceIndex];
    if (!canAuthenticate(instance)) { return; }

    const oauthClient = instance.oauth_client;
    if (!oauthClient) { return; }

    pending = new Deferred<string>();

    this.pendingSignIns.set(targetCredential, pending);
    this.fire('start-sign-in', instance);

    (async () => {
      let authenticated = false;
      let result = '';
      try {
        // Trigger the OAuth-based sign-in flow.
        result = await oauthClient.startAuthCodeFlow();

        // If sign-in is successful, mark the corresponding instance as authenticated now.
        authenticated = true;
      } catch (err) {
        // clear the auth mark if there is an error
        this.fire('error', (err as Error).message);
      }

      this.credentials = this.credentials.with(instanceIndex, Object.assign({}, instance, { authenticated }));
      this.pendingSignIns.delete(targetCredential);
      this.fire('end-sign-in', instance, true);
      this.fire('credentials', this.credentials);
      pending.resolve(result);
    })();

    return pending;

  }
}
