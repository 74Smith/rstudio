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
  credentialKey?: string & keyof T;
  defaultCredential: string | null = null;
  csrfToken?: string;
  credentials: T[] = [];

  fetchedCredentials = false;

  pendingSignIns = new Map<string, Deferred<string>>();

  urlPrefix = '../../../';

  constructor(storageKey: string, credentialKey?: string & keyof T) {
    super();
    this.storageKey = storageKey;
    this.credentialKey = credentialKey;
    this.defaultCredential = window.localStorage.getItem(storageKey) || this.getDefaultCredential();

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
    let cred = this.defaultCredential;
    if (cred === null) {
      if (this.credentialKey) {
        cred = this.credentials.at(0)?.[this.credentialKey] ? String(this.credentials[0][this.credentialKey]) : null;
      } else {
        cred = typeof this.credentials[0] !== 'undefined' ? String(this.credentials[0]) : null;
      }
    }
    return cred;
  }

  setDefaultCredential(cred: string) {
    this.defaultCredential = cred;
    window.localStorage.setItem(this.storageKey, cred);
  }

  /**
   * Populates available Credential instances.
   */
  async fetchCredentials(): Promise<T[]> { return []; }

  async signIn(targetCredential: string) {
    if (!targetCredential) { return; }

    let pending = this.pendingSignIns.get(targetCredential);
    if (pending) { return pending; }

    const instanceIndex = this.credentials.findIndex(instance => { 
      if (typeof instance === 'string') {
        return instance === targetCredential;
      } else if (typeof instance === 'object' && this.credentialKey && this.credentialKey in instance) {
        return instance[this.credentialKey] === targetCredential;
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

      this.credentials.splice(instanceIndex, 1, Object.assign({}, instance, { authenticated }));
      //  Set the credentials property to it's own value so react notices the change
      this.credentials = [ ...this.credentials ];
      this.pendingSignIns.delete(targetCredential);
      this.fire('end-sign-in', instance, authenticated);
      this.fire('credentials', this.credentials);
      pending.resolve(result);
    })();

    return pending;
  }
}
