/*
 * WorkbenchOAuthClient.ts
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

import { ServerError } from 'launcher/LauncherModel';
import { Evt } from './evt';

export interface WorkbenchOAuthClientEvents {
  'auth-flow-complete': (token: string) => void
}

/**
 * An OAuth2 client that uses Workbench's existing generic redirect support for
 * an authorization code flow. Since the client ID is visible to the end user
 * (we're running in their browser, after all), this is not a "confidential"
 * client and we make sure to use PKCE.
 */
export class WorkbenchOAuthClient extends Evt<WorkbenchOAuthClientEvents> {
  constructor(readonly clientId: string,
              readonly authUrl: string,
              readonly issuer: string,
              readonly scopes: string[],
              readonly serverUrl: string,
              readonly csrfToken: string) 
  {
    super();
  }

  // Satisfies the OAuthClient interface required by the launcher.js client.
  async startAuthCodeFlow() : Promise<string> {
    const { state, codeVerifier, params } = await generateOAuthParamsWithPKCE();
    params.set('scope', this.scopes.join(' '));
    params.set('client_id', this.clientId);
    params.set('redirect_uri', this.serverUrl + '/oauth_redirect_callback');

    const win = window.open(this.authUrl + '?' + params, '_blank');

    let timerId = -1;

    // deferred promise pattern
    let resolver = (error = '') => { error; };
    const deferred = new Promise<string | undefined>(resolve => { 
      resolver = resolve; 
      // contingency for if it takes too long
      // this could happen if, for whatever reason, the redirects invalidate
      // our ability to use the window handle as we expect to be able to
      timerId = window.setTimeout(() => { resolver(''); }, 60_000);
    });

    // use the window handle to listen for incoming messages posted within
    // the window itself. This will let us know when the page has loaded,
    // because our OAuth completed page includes a `postMessage` call
    win?.addEventListener('message', evt => {
      if (!evt.isTrusted) { return; }
      if (evt.data.prefix !== 'oauth2_auth_complete') { return; }
      window.clearTimeout(timerId);

      // remotely resolve the deferred promise
      resolver(evt.data.result === 'succeeded' ? '' : evt.data.message);
    });

    // Wait for the deferred promise to be resolved either by the auth
    // completed page or by the timeout after ten seconds.
    // Any truthy (non-empty) string is treated as an error
    const result = await deferred;
    if (result) {
      throw Error(result);
    }

    // Fetch the code that was sent to Workbench's general-purpose OAuth2
    // redirect URL. We could do this on the backend, but it seems more fair
    // to make the frontend the user is interacting with for this flow wait
    // rather than the (shared) backend.
    const code = await this.fetchAuthCode(state);

    // Ask Workbench to exchange the code for an access token and store it on
    // the backend.
    const token = await this.exchangeAuthCode(code, codeVerifier);
    this.fire('auth-flow-complete', token);
    return token;
  }

  private async fetchAuthCode(state: string): Promise<string> {
    const codeEndpoint = `${this.serverUrl}/oauth_code?state=${state}`;
    const retryCodes = [ 404, 429, 503 ];

    const getCode = async () => {
      const response = await fetch(codeEndpoint);
      if (retryCodes.includes(response.status)) { return null; }
      if (response.status !== 200) {
        throw Error(`Failed to retrieve authorization code: ${response.statusText}`);
      }
      let result: { code: string };
      try {
        result = await response.json();
      } catch (err) {
        throw Error('Failed to parse authorization code response from the Workbench server');
      }
      return result.code;
    };

    // Poll Workbench for the authorization code (with exponential backoff).
    let tries = 0;
    while (tries < 7) {
      const code = await getCode();
      if (code !== null) {
        return code;
      }
      // Generate a waiting period in the range of [1, 2^i) seconds. This
      // injects some "jitter" intro retries.
      const delay = 1 + Math.random() * (Math.pow(2, tries) - 1);
      await wait(delay);
      tries += 1;
    }

    throw Error('Timed out waiting for OAuth2 authorization code flow to finish');
  }

  private async exchangeAuthCode(code: string, codeVerifier: string) : Promise<string> {
    const codeEndpoint = `${this.serverUrl}/oauth_exchange`;
    const response = await fetch(codeEndpoint, {
      method: 'POST',
      headers: {
        'Content-Type': 'application/json; charset=utf-8',
        ...(this.csrfToken !== '' && { 'X-RS-CSRF-Token': this.csrfToken })
      },
      body: JSON.stringify({
        method: 'oauth_exchange',
        kwparams: {
          code: code,
          code_verifier: codeVerifier,
          redirect_uri: this.serverUrl + '/oauth_redirect_callback',
          issuer: this.issuer
        }
      })
    });
    if (response.status !== 200) {
      throw Error(`Failed to exchange authorization code: ${response.statusText}`);
    }
    let result: IOAuthExchangeResult;
    try {
      result = await response.json();
    } catch (err) {
      throw Error('Failed to parse authorization code exchange response from the Workbench server');
    }
    if (!result.error) {
      return result.scope ?? '';
    }
    throw Error(`Error ${result.error?.code}: ${result.error?.message}`);
  }
}

const generateOAuthParamsWithPKCE = async () => {
  if (!crypto.subtle) {
    throw Error('Cannot initiate an OAuth2 authorization code flow. Are you using HTTPS?');
  }

  const stateArray = new Uint8Array(16);
  self.crypto.getRandomValues(stateArray);
  const state = base64UrlEncode(stateArray);

  const codeVerifierArray = new Uint8Array(32);
  self.crypto.getRandomValues(codeVerifierArray);
  const codeVerifier = base64UrlEncode(codeVerifierArray);

  const digest = await crypto.subtle.digest(
    'SHA-256', new TextEncoder().encode(codeVerifier));

  return {
    state: state,
    codeVerifier: codeVerifier,
    params: new URLSearchParams({
      response_type: 'code',
      code_challenge_method: 'S256',
      code_challenge: base64UrlEncode(new Uint8Array(digest)),
      state: state
    })
  };
};

const base64UrlEncode = (buf: Uint8Array) => {
  // return btoa(String.fromCharCode.apply(null, buf))
  return btoa(String.fromCharCode(...new Uint8Array(buf)))
    .replace(/\+/g, '-').replace(/\//g, '_').replace(/=+$/, '');
};

async function wait(delaySeconds: number) {
  return new Promise(resolve => window.setTimeout(resolve, delaySeconds * 1000));
}

interface IOAuthExchangeResult {
  error?: ServerError;
  result: boolean;
  scope?: string;
}
