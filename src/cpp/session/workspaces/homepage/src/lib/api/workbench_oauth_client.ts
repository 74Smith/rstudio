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

import type { ServerError } from "@/lib/api/launcher_types"
import { Deferred } from "@/lib/deferred"
import { handle401 } from "@/lib/navigation"

/**
 * An OAuth2 client that uses Workbench's existing generic redirect support for
 * an authorization code flow. Since the client ID is visible to the end user
 * (we're running in their browser, after all), this is not a "confidential"
 * client and we make sure to use PKCE.
 */
export class WorkbenchOAuthClient {
  pollingTimer = -1

  clientId: string
  authUrl: string
  issuer: string
  scopes: string[]
  serverUrl: string
  csrf?: string

  constructor(clientId: string, authUrl: string, issuer: string, scopes: string[], serverUrl: string, csrf?: string) {
    this.clientId = clientId
    this.authUrl = authUrl
    this.issuer = issuer
    this.scopes = scopes
    this.serverUrl = serverUrl.replace(/\/$/, "") // ensure no trailing slash
    this.csrf = csrf
  }

  // Satisfies the OAuthClient interface required by the launcher.js client.
  async startAuthCodeFlow(): Promise<string> {
    const { state, codeVerifier, params } = await generateOAuthParamsWithPKCE()
    if (this.scopes.length > 0) {
      params.set("scope", this.scopes.join(" "))
    }
    params.set("client_id", this.clientId)
    params.set("redirect_uri", this.serverUrl + "/oauth_redirect_callback")

    const url = new URL(this.authUrl)
    params.forEach((value, key) => {
      url.searchParams.set(key, value)
    })
    window.open(url, "_blank")

    // Fetch the code that was sent to Workbench's general-purpose OAuth2
    // redirect URL. We could do this on the backend, but it seems more fair
    // to make the frontend the user is interacting with for this flow wait
    // rather than the (shared) backend.
    const code = await this.fetchAuthCode(state)

    // Ask Workbench to exchange the code for an access token and store it on
    // the backend.
    const token = await this.exchangeAuthCode(code, codeVerifier)
    return token
  }

  async cancel() {
    window.clearTimeout(this.pollingTimer)
  }

  private async fetchAuthCode(state: string): Promise<string> {
    const codeEndpoint = `${this.serverUrl}/oauth_code?state=${state}`
    const retryCodes = [404, 429, 503]

    const getCode = async () => {
      const response = await fetch(codeEndpoint)

      handle401(response)

      if (retryCodes.includes(response.status)) {
        return null
      }
      if (response.status !== 200) {
        throw Error(`Failed to retrieve authorization code: ${response.statusText}`)
      }
      let result: { code: string }
      try {
        result = (await response.json()) as { code: string }
      } catch (_err) {
        throw Error("Failed to parse authorization code response from the Workbench server")
      }
      return result.code
    }

    window.clearTimeout(this.pollingTimer)
    // Poll Workbench for the authorization code (with exponential backoff).
    let tries = 0
    const start = Date.now()
    const result = new Deferred<string>()

    const poll = async () => {
      if (tries >= 7) {
        result.reject(Error("Timed out waiting for OAuth2 authorization code flow to finish"))
      }

      const code = await getCode()
      if (code !== null) {
        result.resolve(code)
        return
      }

      // poll every five seconds for the first 30 seconds, then exp back-off
      // Generate a waiting period in the range of [1, 2^i) seconds. This
      // injects some "jitter" into retries.
      let delay = 5
      if (Date.now() - start > 30_000) {
        delay = 1 + Math.max(5, Math.random() * (Math.pow(2, tries) - 1))
        tries += 1
      }

      this.pollingTimer = window.setTimeout(() => {
        poll()
      }, delay * 1000)
    }

    poll()
    return await result
  }

  private async exchangeAuthCode(code: string, codeVerifier: string): Promise<string> {
    const codeEndpoint = `${this.serverUrl}/oauth_exchange`
    const response = await fetch(codeEndpoint, {
      method: "POST",
      headers: {
        "Content-Type": "application/json; charset=utf-8",
        ...(this.csrf !== "" && { "X-RS-CSRF-Token": this.csrf })
      },
      body: JSON.stringify({
        method: "oauth_exchange",
        kwparams: {
          code: code,
          code_verifier: codeVerifier,
          redirect_uri: this.serverUrl + "/oauth_redirect_callback",
          issuer: this.issuer,
          clientId: this.clientId
        }
      })
    })

    handle401(response)

    if (response.status !== 200) {
      throw Error(`Failed to exchange authorization code: ${response.statusText}`)
    }
    let result: OAuthExchangeResult
    try {
      result = (await response.json()) as OAuthExchangeResult
    } catch (_err) {
      throw Error("Failed to parse authorization code exchange response from the Workbench server")
    }
    if (!result.error) {
      return result.scope ?? ""
    }
    let description = (result.error.properties?.description as string | undefined) ?? ""
    const oauthErrorCode = (result.error.properties?.oauth2_error_code as string) || ""

    if (oauthErrorCode.startsWith("invalid_client")) {
      description += ". Client ID or Secret may be incorrect for this credential."
    }
    throw Error(
      `Error ${result.error.code.toString(10)}: ${result.error.message}${description ? `\n${description}` : ""}`
    )
  }

  async clearTokens() {
    const codeEndpoint = `${this.serverUrl}/delete_oauth_tokens`
    const response = await fetch(codeEndpoint, {
      method: "POST",
      headers: {
        "Content-Type": "application/json; charset=utf-8",
        ...(this.csrf !== "" && { "X-RS-CSRF-Token": this.csrf })
      },
      body: JSON.stringify({
        method: "delete_oauth_tokens",
        params: [this.issuer]
      })
    })

    handle401(response)

    if (response.status !== 200) {
      throw Error(`Failed to delete tokens: ${response.statusText}`)
    }
    let result: DeleteTokensResult
    try {
      result = (await response.json()) as DeleteTokensResult
    } catch (_err) {
      throw Error("Failed to parse delete tokens response from the Workbench server")
    }
    if (!result.error) {
      return
    }
    const description = (result.error.properties?.description as string | undefined) ?? ""
    throw Error(
      `Error ${result.error.code.toString(10)}: ${result.error.message}${description ? `\n${description}` : ""}`
    )
  }
}

const generateOAuthParamsWithPKCE = async () => {
  // it's actually necessary to check for this, regardless of what ts thinks
  // eslint-disable-next-line @typescript-eslint/no-unnecessary-condition
  if (!crypto.subtle) {
    throw Error("Cannot initiate an OAuth2 authorization code flow. Are you using HTTPS?")
  }

  const stateArray = new Uint8Array(16)
  self.crypto.getRandomValues(stateArray)
  const state = base64UrlEncode(stateArray)

  const codeVerifierArray = new Uint8Array(32)
  self.crypto.getRandomValues(codeVerifierArray)
  const codeVerifier = base64UrlEncode(codeVerifierArray)

  const digest = await crypto.subtle.digest("SHA-256", new TextEncoder().encode(codeVerifier))

  return {
    state: state,
    codeVerifier: codeVerifier,
    params: new URLSearchParams({
      response_type: "code",
      code_challenge_method: "S256",
      code_challenge: base64UrlEncode(new Uint8Array(digest)),
      state: state
    })
  }
}

const base64UrlEncode = (buf: Uint8Array) => {
  // return btoa(String.fromCharCode.apply(null, buf))
  return window
    .btoa(String.fromCharCode(...new Uint8Array(buf)))
    .replace(/\+/g, "-")
    .replace(/\//g, "_")
    .replace(/=+$/, "")
}

interface OAuthExchangeResult {
  error?: ServerError
  result: boolean
  scope?: string
}

export interface DeleteTokensResult {
  error?: ServerError
  result: boolean
}

export class OauthClientSuccess extends WorkbenchOAuthClient {
  constructor() {
    super("clientId", "authUrl", "issuer", ["scopes"], "serverUrl", "csrfToken")
  }
  async startAuthCodeFlow() {
    return "fake token"
  }
  async clearTokens() {
    /* do nothing */
  }
}

export class OauthClientFailure extends WorkbenchOAuthClient {
  constructor() {
    super("clientId", "authUrl", "issuer", ["scopes"], "serverUrl", "csrfToken")
  }
  async startAuthCodeFlow(): Promise<string> {
    const wait = new Deferred<boolean>()
    // push the error event to the end of the event loop
    this.pollingTimer = window.setTimeout(() => {
      wait.resolve(false)
    })
    await wait
    throw new Error("fake error")
  }
  async clearTokens() {
    throw new Error("fake error")
  }
}
