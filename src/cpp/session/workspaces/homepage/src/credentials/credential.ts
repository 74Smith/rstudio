import type { OAuthClient } from "@/lib/api/launcher_types"
import type { ZodApiError } from "@/lib/api/schemas"
import { Deferred } from "@/lib/deferred"
import { Evt } from "@/lib/evt"

export interface CredentialEvents<T> {
  error: (error: string, credential?: string) => void
  credentials: (instances: T[]) => void
  "set-active-credential": (credential?: string) => void
  "set-use-credential": (useCredential: boolean) => void
  "add-credential": (instance: T) => void
  "end-sign-in": (instance: T, authenticated?: boolean, cancelled?: boolean) => void
  "start-sign-in": (instance: T) => void
  "signed-out": (instance: T) => void
}

interface CanAuthenticate {
  oauth_client: OAuthClient | null
  authenticated: boolean
}

export function canAuthenticate(credential: unknown): credential is CanAuthenticate {
  return typeof credential === "object" && credential !== null && Object.hasOwn(credential, "oauth_client")
}

export function isAuthenticated(credential: unknown) {
  if (!credential) {
    return false
  }
  if (
    typeof credential === "object" &&
    "authenticated" in credential &&
    typeof credential.authenticated === "boolean"
  ) {
    return credential.authenticated
  }

  return true
}

export class Credential<T = unknown> extends Evt<CredentialEvents<T>> {
  // Store the last Credential instance select, if any, as the default.
  storageKey: string
  providerName?: string
  credentialKey?: string & keyof T
  defaultCredential?: string
  activeCredential?: string
  use = false

  credentials: T[] = []

  fetchedCredentials = false

  pendingSignIns = new Map<string, Deferred<string>>()

  urlPrefix = "../../../"

  apiError?: ZodApiError

  constructor(storageKey: string, credentialKey?: string & keyof T) {
    super()
    this.storageKey = storageKey
    this.credentialKey = credentialKey
    // force "null" from possible getItem result to be "undefined" instead
    this.defaultCredential = this.getDefaultCredential()
    this.activeCredential = this.defaultCredential ?? undefined
  }

  async init() {
    if (!this.fetchedCredentials) {
      try {
        this.fetchedCredentials = true
        this.credentials = await this.fetchCredentials()

        // force the active credential to be in the list of available credentials
        // clear the invalid default
        if (this.defaultCredential) {
          const [index] = this.getCredential(this.defaultCredential)
          if (index === -1) {
            this.setDefaultCredential()
            const firstUsable = this.firstUsableCredential()
            if (firstUsable) {
              this.setActiveCredential(firstUsable)
            }
          }
        }

        this.fire("credentials", this.credentials)
      } catch (err) {
        this.fetchedCredentials = false
        this.fire("error", (err as Error).message)
      }
    }
    if (!this.activeCredential) {
      this.setUseCredential(true, this.getDefaultCredential())
    }
  }

  getDefaultCredential() {
    const item = window.localStorage.getItem(this.storageKey)
    if (item) {
      return item
    }
    let cred = this.defaultCredential ?? this.firstUsableCredential()
    if (typeof cred === "undefined") {
      const credType = typeof this.credentials[0]
      if (this.credentialKey) {
        cred = this.credentials.at(0)?.[this.credentialKey]
          ? String(this.credentials[0][this.credentialKey])
          : undefined
      } else {
        cred = credType !== "undefined" && credType !== "object" ? String(this.credentials[0]) : undefined
      }
    }
    return cred
  }

  setDefaultCredential(cred?: string) {
    this.defaultCredential = cred
    if (!cred) {
      localStorage.removeItem(this.storageKey)
      return
    }
    window.localStorage.setItem(this.storageKey, cred)
  }

  setActiveCredential(credential?: string) {
    this.activeCredential = credential
    if (!this.canUse(credential)) {
      this.use = false
      this.fire("set-use-credential", false)
    }
    this.fire("set-active-credential", credential)
  }

  firstUsableCredential() {
    const firstUsable =
      this.credentials.find((cred) => isAuthenticated(cred)) ?? this.credentials.find((cred) => canAuthenticate(cred))
    if (typeof firstUsable === "string") {
      return firstUsable
    } else if (
      firstUsable &&
      typeof firstUsable === "object" &&
      this.credentialKey &&
      this.credentialKey in firstUsable
    ) {
      return String(firstUsable[this.credentialKey])
    }
  }

  setUseCredential(use: boolean, credential = this.activeCredential) {
    if (!credential && use) {
      // find first available "usable" credential or pick the default
      credential = this.firstUsableCredential()
    }

    if (credential) {
      this.activeCredential = credential
    }
    if (use) {
      this.use = this.canUse()
    } else {
      this.use = false
    }

    this.fire("set-use-credential", this.use)
    this.fire("set-active-credential", this.activeCredential)
  }

  /**
   * Populates available Credential instances.
   */
  async fetchCredentials(): Promise<T[]> {
    return []
  }

  getCredential(targetCredential = this.activeCredential): [number, T] | [-1] {
    if (!targetCredential) {
      return [-1]
    }

    const credentialIndex = this.credentials.findIndex((credential) => {
      if (typeof credential === "string") {
        return credential === targetCredential
      } else if (
        credential &&
        typeof credential === "object" &&
        this.credentialKey &&
        this.credentialKey in credential
      ) {
        return credential[this.credentialKey] === targetCredential
      }
    })
    if (credentialIndex === -1) {
      return [-1]
    }

    const credential = this.credentials[credentialIndex]
    return [credentialIndex, credential]
  }

  getSignedIn(): string[] {
    const result: string[] = []
    for (const credential of this.credentials) {
      if (isAuthenticated(credential)) {
        if (typeof credential === "string") {
          result.push(credential)
        } else if (
          credential &&
          typeof credential === "object" &&
          this.credentialKey &&
          this.credentialKey in credential
        ) {
          result.push(String(credential[this.credentialKey]))
        }
      }
    }
    return result
  }

  getCredentialName(targetCredential = this.activeCredential) {
    const [, credential] = this.getCredential(targetCredential)

    if (!credential) {
      return targetCredential
    }
    if (typeof credential === "string") {
      return credential
    }
    if (this.credentialKey) {
      return credential[this.credentialKey]
    }
  }

  exists(targetCredential = this.activeCredential) {
    const [, cred] = this.getCredential(targetCredential)
    return !!cred
  }

  canAuthenticate(targetCredential = this.activeCredential) {
    const [, cred] = this.getCredential(targetCredential)
    if (!cred) {
      return false
    }

    // if you're already signed in, you can't sign in again
    return !isAuthenticated(cred) && canAuthenticate(cred)
  }

  canUse(targetCredential = this.activeCredential) {
    const [, cred] = this.getCredential(targetCredential)
    if (!cred) {
      return false
    }

    return isAuthenticated(cred)
  }

  pending(targetCredential = this.activeCredential) {
    if (!targetCredential) {
      return false
    }
    return this.pendingSignIns.has(targetCredential)
  }

  async signIn(targetCredential?: string) {
    if (!targetCredential) {
      return
    }

    let pending = this.pendingSignIns.get(targetCredential)
    if (pending) {
      return pending
    }

    const [instanceIndex, instance] = this.getCredential(targetCredential)
    if (!canAuthenticate(instance)) {
      return
    }

    const oauthClient = instance.oauth_client
    if (!oauthClient) {
      return
    }

    pending = new Deferred<string>()

    this.pendingSignIns.set(targetCredential, pending)
    this.fire("start-sign-in", instance)
    ;(async () => {
      let authenticated = false
      let rejected = false
      let result = ""
      try {
        // Trigger the OAuth-based sign-in flow.
        result = await oauthClient.startAuthCodeFlow()

        // If sign-in is successful, mark the corresponding instance as authenticated now.
        authenticated = true
      } catch (err) {
        // clear the auth mark if there is an error
        this.fire("error", (err as Error).message, targetCredential)
        pending.reject(err)
        rejected = true
      }

      // Set the credentials property to it's own value so react notices the change
      this.credentials = [...this.credentials]
      this.credentials[instanceIndex] = Object.assign({}, instance, { authenticated })
      this.pendingSignIns.delete(targetCredential)
      this.fire("end-sign-in", instance, authenticated)
      this.fire("credentials", this.credentials)

      if (rejected) {
        return
      }

      pending.resolve(result)
    })()

    return pending
  }

  async cancelSignIn(targetCredential?: string) {
    if (!targetCredential) {
      return
    }

    const pending = this.pendingSignIns.get(targetCredential)
    if (!pending) {
      return
    }

    this.pendingSignIns.delete(targetCredential)

    const [instanceIndex, instance] = this.getCredential(targetCredential)
    if (!instance) {
      return
    }

    if (canAuthenticate(instance)) {
      instance.oauth_client?.cancel()
    }

    this.credentials = [...this.credentials]
    this.credentials[instanceIndex] = Object.assign({}, instance, { authenticated: false })

    this.fire("end-sign-in", instance, false, true)
    this.fire("credentials", this.credentials)
  }

  async signOut(targetCredential?: string) {
    if (!targetCredential) {
      return
    }

    const [instanceIndex, instance] = this.getCredential(targetCredential)
    if (!canAuthenticate(instance)) {
      return
    }

    const oauthClient = instance.oauth_client
    if (!oauthClient) {
      return
    }

    try {
      await oauthClient.clearTokens()
      this.fire("signed-out", instance)
    } catch (err) {
      this.fire("error", (err as Error).message, targetCredential)
    }

    // Since we don't know the cause of the error on the backend, we should
    // still assume that we are now unauthenticated.
    this.credentials = [...this.credentials]
    this.credentials[instanceIndex] = Object.assign({}, instance, { authenticated: false })
    this.fire("credentials", this.credentials)

    // un-use the credential if it's the one that was signed out
    if (targetCredential === this.activeCredential) {
      this.setUseCredential(false)
    }
  }
}
