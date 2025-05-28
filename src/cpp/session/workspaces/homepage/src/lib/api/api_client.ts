import { zodSchemaModel, type ZodModel } from "@/components/projects/utils"
import { env } from "@/env"
import { ZodSchema } from "zod"
import { BadRequestError, HttpError, UnauthorizedError } from "./errors"
import type { InfoResult, LaunchSessionResult, LaunchSpec } from "./launcher_types"
import { type NewSessionRequest, type NewSessionResult } from "./types"

const API_PREFIX = env.PUBLIC_CONFIG_API_PATH_PREFIX
const LAUNCHER_PREFIX = "../../../"

export type ApiPaths = ["model", "new_session_url", "update_session_launch_params"]

export type ApiPath = ApiPaths[number]

export function API(path: ApiPath) {
  return `${API_PREFIX}${path}`
}

export type LauncherPaths = ["launch_session", "get_info"]
export type LauncherPath = LauncherPaths[number]

export function LAUNCHER(path: LauncherPath) {
  return `${LAUNCHER_PREFIX}${path}`
}

const CSRF_HEADER = "X-Rs-Csrf-Token"

export class ApiClient {
  onUnauthorized?: () => void
  csrf?: string

  constructor({ onUnauthorized }: { onUnauthorized?: () => void } = {}) {
    this.onUnauthorized = onUnauthorized
  }

  async execute<T>(
    path: string,
    init?: RequestInit,
    schema?: ZodSchema,
    bypass: (code: number) => boolean = () => false
  ): Promise<T> {
    const options: RequestInit = {
      redirect: "manual",
      headers: {
        "Content-Type": "application/json",
        Accept: "application/json",
        ...(this.csrf && { [CSRF_HEADER]: this.csrf })
      },
      ...init
    }
    try {
      const response = await fetch(path, options)

      // 200-299: Success
      if (response.ok || bypass(response.status)) {
        const json = (await response.json()) as T
        // On success, attempt to parse the response using zod.
        // We do not want to use the parsed response, but can use the errors for debugging purposes.
        if (schema) {
          try {
            schema.parse(json)
          } catch (e) {
            console.warn(e)
          }
        }
        return json
      }

      // 30X: Redirects
      if (
        response.type === "opaqueredirect" ||
        response.redirected ||
        (response.status >= 300 && response.status <= 399)
      ) {
        this.onUnauthorized?.()
        throw new UnauthorizedError()
      }

      // 403
      if (response.status === 403) {
        this.onUnauthorized?.()
        throw new UnauthorizedError()
      }

      // Parse error Response from body
      const json = (await response.json()) as unknown

      // 40X: Bad Requests
      if (response.status >= 400 && response.status <= 499) {
        throw new BadRequestError(json)
      }

      // 50X: Server Errors
      throw new HttpError(json)
    } catch (e) {
      if (e instanceof HttpError) {
        throw e
      }

      throw new HttpError(e)
    }
  }

  /**
   * API call to fetch the model
   */
  async fetchModel(options?: { timestamp?: number }): Promise<ZodModel> {
    let url = API("model")
    if (options?.timestamp) {
      url += `?timestamp=${options.timestamp.toString()}`
    }

    return this.execute(url, undefined, zodSchemaModel)
  }

  /**
   * API call to fetch launcher info
   */
  async getLauncherInfo(): Promise<InfoResult> {
    return this.execute(LAUNCHER("get_info"), {
      method: "POST",
      body: JSON.stringify({ method: "get_info" })
    })
  }

  /**
   * API call to create a new session URL
   */
  async newSessionUrl(params: NewSessionRequest): Promise<NewSessionResult> {
    return this.execute(API("new_session_url"), {
      method: "POST",
      body: JSON.stringify(params)
    })
  }

  /**
   * API call to launch a new session
   */
  async launchSession(launchSpec: LaunchSpec, sessionUrl: string, username: string): Promise<LaunchSessionResult> {
    return this.execute(LAUNCHER("launch_session"), {
      method: "POST",
      body: JSON.stringify({
        kwparams: {
          launch_parameters: launchSpec,
          session_url: sessionUrl,
          username: username
        },
        method: "launch_session"
      })
    })
  }

  /**
   * API call to update session launch parameters
   */
  async updateSessionLaunchParams(spec: LaunchSpec, sessionId: string): Promise<void> {
    return this.execute(API("update_session_launch_params"), {
      method: "POST",
      body: JSON.stringify({
        launch_parameters: spec,
        session_id: sessionId
      })
    })
  }
}
