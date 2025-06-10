import { zodSchemaModel, type ZodModel } from "@/components/projects/utils"
import { env } from "@/env"
import { type ZodTypeAny } from "zod"
import { BadRequestError, HttpError, UnauthorizedError } from "./errors"
import type { InfoResult, LaunchSessionResult, LaunchSpec, ServerError } from "./launcher_types"
import {
  type AddAppRoleRequest,
  type AwsRolesResult,
  type DatabricksInstancesResult,
  type NewSessionRequest,
  type NewSessionResult,
  type SnowflakeAccountsResult,
  type SnowflakeRefreshRolesResult,
  type SnowflakeRolesResult
} from "./types"

import { ROOT } from "@/lib/constants"

const API_PREFIX = env.PUBLIC_CONFIG_API_PATH_PREFIX
const LAUNCHER_PREFIX = env.PUBLIC_LAUNCHER_API_PATH_PREFIX
const CREDS_PREFIX = env.PUBLIC_CREDS_API_PATH_PREFIX

export type ApiPaths = [
  "model",
  "new_session_url",
  "update_session_launch_params",
  "set_session_label",
  "suspend_sessions",
  "shutdown_sessions"
]
export type ApiPath = ApiPaths[number]

export function API(path: ApiPath) {
  return `${API_PREFIX}${path}`
}

export type LauncherPaths = ["launch_session", "get_info"]
export type LauncherPath = LauncherPaths[number]

export function LAUNCHER(path: LauncherPath) {
  return `${LAUNCHER_PREFIX}${path}`
}

export type CredsPaths = [
  "aws_roles",
  "databricks_instances",
  "snowflake_accounts",
  "snowflake_roles",
  "refresh_snowflake_roles",
  "add_app_role"
]
export type CredsPath = CredsPaths[number]
export function CREDS(path: CredsPath) {
  return `${CREDS_PREFIX}${path}`
}

const CSRF_HEADER = "X-Rs-Csrf-Token"

export class ApiClient {
  csrfToken?: string
  onUnauthorized?: () => void

  constructor({ csrfToken, onUnauthorized }: { csrfToken?: string; onUnauthorized?: () => void } = {}) {
    this.csrfToken = csrfToken
    this.onUnauthorized = onUnauthorized
  }

  async execute<T>(
    path: string,
    init?: RequestInit,
    schema?: ZodTypeAny,
    bypass: (code: number) => boolean = () => false
  ): Promise<T> {
    const options: RequestInit = {
      redirect: "manual",
      headers: {
        "Content-Type": "application/json",
        Accept: "application/json",
        ...(this.csrfToken && { [CSRF_HEADER]: this.csrfToken })
      },
      ...init
    }
    try {
      const url = new URL(path, ROOT)
      const response = await fetch(url, options)

      // 200-299: Success
      if (response.ok || bypass(response.status)) {
        // The API sometimes returns an empty response body, which is not valid JSON.
        // We can handle this safely by returning undefined when the value is empty.
        const text = await response.text()
        const json = text ? (JSON.parse(text) as T) : undefined
        // On success, attempt to parse the response using zod.
        // We do not want to use the parsed response, but can use the errors for debugging purposes.
        if (schema && json) {
          try {
            return schema.parse(json) as T
          } catch (e) {
            console.warn(e)
          }
        }
        return json as T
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
  async fetchModel(options?: { timestamp?: number; signal?: AbortSignal }): Promise<ZodModel> {
    let url = API("model")
    // 0 is a valid timestamp, however it is falsy so we explicitly check for it.
    if (options?.timestamp === 0 || options?.timestamp) {
      url += `?timestamp=${options.timestamp.toString()}`
    }

    return this.execute<ZodModel>(
      url,
      {
        signal: options?.signal
      },
      zodSchemaModel
    )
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

  async suspendSession(ids: string[]): Promise<void> {
    // If no ids are provided, do nothing
    if (ids.length === 0) {
      console.warn("No session IDs provided for suspension.")
      return
    }

    return this.execute<undefined>(`${API("suspend_sessions")}?sessionIds=${ids.join(",")}`, {
      method: "GET"
    })
  }

  async quitSessions(ids: string[]): Promise<void> {
    // If no ids are provided, do nothing
    if (ids.length === 0) {
      console.warn("No session IDs provided for suspension.")
      return
    }

    return this.execute<undefined>(`${API("shutdown_sessions")}?sessionIds=${ids.join(",")}`, {
      method: "GET"
    })
  }

  async renameSession(sessionId: string, name: string): Promise<void> {
    // name must not be empty or all whitespace
    if (!name.trim()) {
      console.warn("Attempted to rename session with an empty name")
      return
    }

    const params = new URLSearchParams()
    params.set("sessionId", sessionId)
    return this.execute<undefined>(`${API("set_session_label")}?${params.toString()}`, {
      method: "POST",
      body: JSON.stringify({
        label: name
      })
    })
  }

  /* ------ managed credentials ------ */

  async getAwsRoles(): Promise<AwsRolesResult> {
    return this.execute(CREDS("aws_roles"), {
      method: "POST",
      body: JSON.stringify({
        method: "aws_roles"
      })
    })
  }

  async getDatabricksInstances(): Promise<DatabricksInstancesResult> {
    return this.execute(CREDS("databricks_instances"), {
      method: "POST",
      body: JSON.stringify({
        method: "databricks_instances"
      })
    })
  }

  async getSnowflakeAccounts(): Promise<SnowflakeAccountsResult> {
    return this.execute(CREDS("snowflake_accounts"), {
      method: "POST",
      body: JSON.stringify({
        method: "snowflake_accounts"
      })
    })
  }

  async getSnowflakeRoles(): Promise<SnowflakeRolesResult> {
    return this.execute(CREDS("snowflake_roles"), {
      method: "POST",
      body: JSON.stringify({
        method: "snowflake_roles"
      })
    })
  }

  async refreshSnowflakeRoles(): Promise<SnowflakeRefreshRolesResult> {
    return this.execute(CREDS("refresh_snowflake_roles"), {
      method: "POST",
      body: JSON.stringify({
        method: "refresh_snowflake_roles"
      })
    })
  }

  async addAppRole(params: AddAppRoleRequest): Promise<{ result: boolean } & Partial<ServerError>> {
    return this.execute(CREDS("add_app_role"), {
      method: "POST",
      body: JSON.stringify({
        method: "add_app_role",
        params: [params]
      })
    })
  }
}
