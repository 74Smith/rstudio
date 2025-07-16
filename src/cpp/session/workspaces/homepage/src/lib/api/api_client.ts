import { z, type ZodTypeAny } from "zod"
import { MAX_JOB_OUTPUT_SIZE } from "../constants"
import { VSCode, type Positron } from "../workbenches"
import { BadRequestError, HttpError, NotFoundError, UnauthorizedError } from "./errors"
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
import { decodeStreamLines } from "@/lib/utils"
import {
  zodSchemaCodeOssDbResult,
  zodSchemaGetAuditedJobDetailsResult,
  zodSchemaGetAuditedJobResult,
  zodSchemaGetCompletedAuditedJobsResponse,
  zodSchemaGetJobResult,
  zodSchemaGetJobsResult,
  zodSchemaGetLastSeenResponse,
  zodSchemaJobOutput,
  zodSchemaJobResources,
  zodSchemaJobStatus,
  zodSchemaModel,
  zodSchemaRpcError,
  type GetCompletedAuditedJobsResponse,
  type ZodCodeOssDbResult,
  type ZodGetAuditedJobDetailsResult,
  type ZodGetAuditedJobResult,
  type ZodGetJobResult,
  type ZodGetJobsResult,
  type ZodGetLastSeenResponse,
  type ZodJobOutput,
  type ZodJobResources,
  type ZodJobStatus,
  type ZodModel,
  type ZodRpcError
} from "@/lib/api/schemas"
import { env } from "@/env"

declare global {
  interface Window {
    workbench?: {
      csrfToken?: string
      root?: string
    }
  }
}

// strip query parameters from the root URL
export const ROOT = (window.workbench?.root ?? window.location.href).split("?")[0]

const WORKSPACES_PREFIX = env.PUBLIC_WORKSPACES_API_PATH_PREFIX
const LAUNCHER_PREFIX = env.PUBLIC_LAUNCHER_API_PATH_PREFIX
const SERVER_PREFIX = env.PUBLIC_SERVER_API_PATH_PREFIX

export type WorkspacesPaths = [
  "model",
  "new_session_url",
  "update_session_launch_params",
  "set_session_label",
  "suspend_sessions",
  "shutdown_sessions",
  "kill_sessions",

  "load_vscode_state",
  "load_positron_state"
]
export type WorkspacesPath = WorkspacesPaths[number]

export function WORKSPACES(path: WorkspacesPath) {
  return `${WORKSPACES_PREFIX}${path}`
}

export type LauncherPaths = [
  "launch_session",
  "get_info",
  "get_job",
  "get_jobs",
  "status_stream",
  "output_stream",
  "resource_utilization_stream",

  "get_audited_job",
  "audited_job_status_stream",
  "audited_job_output_stream",
  "get_auditing_details",
  "download_audited_job_details"
]
export type LauncherPath = LauncherPaths[number]

export function LAUNCHER(path: LauncherPath) {
  return `${LAUNCHER_PREFIX}${path}`
}

export type ServerPaths = [
  "aws_roles",
  "databricks_instances",
  "snowflake_accounts",
  "snowflake_roles",
  "refresh_snowflake_roles",
  "add_app_role",
  "get_last_seen",
  "get_completed_audited_jobs",
  "auth-sign-out"
]
export type ServerPath = ServerPaths[number]
export function SERVER(path: ServerPath) {
  return `${SERVER_PREFIX}${path}`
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

      if (response.status === 404) {
        throw new NotFoundError()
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
    let url = WORKSPACES("model")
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
    return this.execute(WORKSPACES("new_session_url"), {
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
    return this.execute(WORKSPACES("update_session_launch_params"), {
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

    return this.execute<undefined>(`${WORKSPACES("suspend_sessions")}?sessionIds=${ids.join(",")}`, {
      method: "GET"
    })
  }

  async quitSessions(ids: string[]): Promise<void> {
    // If no ids are provided, do nothing
    if (ids.length === 0) {
      console.warn("No session IDs provided for quitting.")
      return
    }

    return this.execute<undefined>(`${WORKSPACES("shutdown_sessions")}?sessionIds=${ids.join(",")}`, {
      method: "GET"
    })
  }

  async killSession(id: string): Promise<void> {
    return this.execute<undefined>(`${WORKSPACES("kill_sessions")}?sessionIds=${id}`, {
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
    return this.execute<undefined>(`${WORKSPACES("set_session_label")}?${params.toString()}`, {
      method: "POST",
      body: JSON.stringify({
        label: name
      })
    })
  }

  /* ------------- regular jobs + streaming ------------- */
  async getJob(id: string): Promise<ZodGetJobResult> {
    return this.execute<ZodGetJobResult>(
      LAUNCHER("get_job"),
      {
        method: "POST",
        body: JSON.stringify({ method: "get_job", params: [id] })
      },
      zodSchemaGetJobResult
    )
  }

  async getJobs(tags: string[]): Promise<ZodGetJobsResult> {
    return this.execute<ZodGetJobsResult>(
      LAUNCHER("get_jobs"),
      {
        method: "POST",
        body: JSON.stringify({ method: "get_jobs", kwparams: { tags } })
      },
      zodSchemaGetJobsResult
    )
  }

  async *streamJobStatus(signal?: AbortSignal) {
    const response = await fetch(LAUNCHER("status_stream"), {
      method: "POST",
      body: JSON.stringify({
        method: "status_stream",
        params: ["", "*"]
      }),
      redirect: "manual",
      headers: {
        "Content-Type": "application/json",
        Accept: "application/json",
        ...(this.csrfToken && { [CSRF_HEADER]: this.csrfToken })
      },
      signal
    })

    const reader = response.body?.getReader()
    if (!reader) {
      throw new HttpError("Response body is not readable or does not exist.")
    }

    try {
      for await (const line of decodeStreamLines(reader)) {
        let parsed: { jobId: string; status: ZodJobStatus } | ZodRpcError | undefined

        try {
          const json = JSON.parse(line) as unknown
          parsed = z
            .union([
              z.object({
                jobId: z.string(),
                status: zodSchemaJobStatus
              }),
              zodSchemaRpcError
            ])
            .parse(json)
        } catch (e) {
          console.error(e)
        }

        if (parsed) {
          if ("error" in parsed) {
            throw new HttpError(parsed.error)
          }
          yield parsed
        }
      }
    } catch (error) {
      throw new HttpError(error)
    } finally {
      reader.releaseLock()
    }

    return response
  }

  async *streamJobOutput(jobId: string, signal?: AbortSignal) {
    const response = await fetch(LAUNCHER("output_stream"), {
      method: "POST",
      body: JSON.stringify({
        method: "output_stream",
        params: ["", jobId]
      }),
      redirect: "manual",
      headers: {
        "Content-Type": "application/json",
        Accept: "application/json",
        ...(this.csrfToken && { [CSRF_HEADER]: this.csrfToken })
      },
      signal
    })

    const reader = response.body?.getReader()
    if (!reader) {
      throw new HttpError("Response body is not readable or does not exist.")
    }

    try {
      let total = 0
      for await (const line of decodeStreamLines(reader)) {
        let parsed: ZodJobOutput | ZodRpcError | undefined

        try {
          const json = JSON.parse(line) as unknown
          parsed = z.union([zodSchemaJobOutput, zodSchemaRpcError]).parse(json)
        } catch (e) {
          console.error(e)
        }

        if (parsed) {
          if ("error" in parsed) {
            throw new HttpError(parsed.error)
          }
          total += parsed.output.length
          if (total > MAX_JOB_OUTPUT_SIZE) {
            // If the total output size exceeds the limit, stop streaming lines
            break
          }
          yield parsed
        }
      }
    } catch (error) {
      throw new HttpError(error)
    } finally {
      reader.releaseLock()
    }

    return response
  }

  async *streamJobResources(jobId: string, signal?: AbortSignal) {
    const response = await fetch(LAUNCHER("resource_utilization_stream"), {
      method: "POST",
      body: JSON.stringify({
        method: "resource_utilization_stream",
        params: ["", jobId]
      }),
      redirect: "manual",
      headers: {
        "Content-Type": "application/json",
        Accept: "application/json",
        ...(this.csrfToken && { [CSRF_HEADER]: this.csrfToken })
      },
      signal
    })

    const reader = response.body?.getReader()
    if (!reader) {
      throw new HttpError("Response body is not readable or does not exist.")
    }

    try {
      for await (const line of decodeStreamLines(reader)) {
        let parsed: ZodJobResources | ZodRpcError | undefined

        try {
          const json = JSON.parse(line) as unknown
          parsed = z.union([zodSchemaJobResources, zodSchemaRpcError]).parse(json)
        } catch (e) {
          console.error(e)
        }

        if (parsed) {
          if ("error" in parsed) {
            throw new HttpError(parsed.error)
          }
          yield parsed
        }
      }
    } catch (error) {
      throw new HttpError(error)
    } finally {
      reader.releaseLock()
    }

    return response
  }

  /* ------------- audited jobs + streaming ------------- */
  async getAuditedJob(id: string) {
    return this.execute<ZodGetAuditedJobResult>(
      LAUNCHER("get_audited_job"),
      {
        method: "POST",
        body: JSON.stringify({ method: "get_job", params: [id] })
      },
      zodSchemaGetAuditedJobResult
    )
  }

  async getCompletedAuditedJobs(offset = 0, limit = 100) {
    return this.execute<GetCompletedAuditedJobsResponse>(
      SERVER("get_completed_audited_jobs"),
      {
        method: "POST",
        body: JSON.stringify({
          method: "get_completed_audited_jobs",
          params: [
            {
              offset,
              limit
            }
          ]
        })
      },
      zodSchemaGetCompletedAuditedJobsResponse
    )
  }

  async getAuditedJobDetails(id: string) {
    return this.execute<ZodGetAuditedJobDetailsResult>(
      LAUNCHER("get_auditing_details"),
      {
        method: "POST",
        body: JSON.stringify({ method: "get_auditing_details", params: [id] })
      },
      zodSchemaGetAuditedJobDetailsResult
    )
  }

  async downloadAuditedJobDetails(id: string) {
    const response = await fetch(LAUNCHER("download_audited_job_details"), {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        Accept: "application/octet-stream",
        ...(this.csrfToken && { [CSRF_HEADER]: this.csrfToken })
      },
      body: JSON.stringify({ method: "download_audited_job_details", params: [id] })
    })

    if (!response.ok) {
      throw new HttpError("Failed to download audited job details")
    }

    const blob = await response.blob()
    return blob
  }

  async *streamAuditedJobStatus(jobId: string, signal?: AbortSignal) {
    const response = await fetch(LAUNCHER("audited_job_status_stream"), {
      method: "POST",
      body: JSON.stringify({
        method: "audited_job_status_stream",
        params: ["", jobId]
      }),
      redirect: "manual",
      headers: {
        "Content-Type": "application/json",
        Accept: "application/json",
        ...(this.csrfToken && { [CSRF_HEADER]: this.csrfToken })
      },
      signal
    })

    const reader = response.body?.getReader()
    if (!reader) {
      throw new HttpError("Response body is not readable or does not exist.")
    }

    try {
      for await (const line of decodeStreamLines(reader)) {
        let parsed: { jobId: string; status: ZodJobStatus } | ZodRpcError | undefined

        try {
          const json = JSON.parse(line) as unknown
          parsed = z
            .union([
              z.object({
                jobId: z.string(),
                status: zodSchemaJobStatus
              }),
              zodSchemaRpcError
            ])
            .parse(json)
        } catch (e) {
          console.error(e)
        }

        if (parsed) {
          if ("error" in parsed) {
            throw new HttpError(parsed.error)
          }
          yield parsed
        }
      }
    } catch (error) {
      throw new HttpError(error)
    } finally {
      reader.releaseLock()
    }

    return response
  }

  async *streamAuditedJobOutput(jobId: string, signal?: AbortSignal) {
    const response = await fetch(LAUNCHER("audited_job_output_stream"), {
      method: "POST",
      body: JSON.stringify({
        method: "audited_job_output_stream",
        params: ["", jobId]
      }),
      redirect: "manual",
      headers: {
        "Content-Type": "application/json",
        Accept: "application/json",
        ...(this.csrfToken && { [CSRF_HEADER]: this.csrfToken })
      },
      signal
    })

    const reader = response.body?.getReader()
    if (!reader) {
      throw new HttpError("Response body is not readable or does not exist.")
    }

    try {
      let total = 0
      for await (const line of decodeStreamLines(reader)) {
        let parsed: ZodJobOutput | ZodRpcError | undefined

        try {
          const json = JSON.parse(line) as unknown
          parsed = z.union([zodSchemaJobOutput, zodSchemaRpcError]).parse(json)
        } catch (e) {
          console.error(e)
        }

        if (parsed) {
          if ("error" in parsed) {
            throw new HttpError(parsed.error)
          }
          total += parsed.output.length
          if (total > MAX_JOB_OUTPUT_SIZE) {
            // If the total output size exceeds the limit, stop streaming lines
            break
          }
          yield parsed
        }
      }
    } catch (error) {
      throw new HttpError(error)
    } finally {
      reader.releaseLock()
    }

    return response
  }

  /* ------ managed credentials ------ */

  async getAwsRoles(): Promise<AwsRolesResult> {
    return this.execute(SERVER("aws_roles"), {
      method: "POST",
      body: JSON.stringify({
        method: "aws_roles"
      })
    })
  }

  async getDatabricksInstances(): Promise<DatabricksInstancesResult> {
    return this.execute(SERVER("databricks_instances"), {
      method: "POST",
      body: JSON.stringify({
        method: "databricks_instances"
      })
    })
  }

  async getSnowflakeAccounts(): Promise<SnowflakeAccountsResult> {
    return this.execute(SERVER("snowflake_accounts"), {
      method: "POST",
      body: JSON.stringify({
        method: "snowflake_accounts"
      })
    })
  }

  async getSnowflakeRoles(): Promise<SnowflakeRolesResult> {
    return this.execute(SERVER("snowflake_roles"), {
      method: "POST",
      body: JSON.stringify({
        method: "snowflake_roles"
      })
    })
  }

  async refreshSnowflakeRoles(): Promise<SnowflakeRefreshRolesResult> {
    return this.execute(SERVER("refresh_snowflake_roles"), {
      method: "POST",
      body: JSON.stringify({
        method: "refresh_snowflake_roles"
      })
    })
  }

  async addAppRole(params: AddAppRoleRequest): Promise<{ result: boolean } & Partial<ServerError>> {
    return this.execute(SERVER("add_app_role"), {
      method: "POST",
      body: JSON.stringify({
        method: "add_app_role",
        params: [params]
      })
    })
  }

  async getLastSeen(username: string, sessionIds: string[]): Promise<ZodGetLastSeenResponse> {
    return this.execute<ZodGetLastSeenResponse>(
      SERVER("get_last_seen"),
      {
        method: "POST",
        body: JSON.stringify({
          method: "get_last_seen",
          kwparams: {
            username: username,
            sessionIds: sessionIds
          }
        })
      },
      zodSchemaGetLastSeenResponse
    )
  }

  // ------------------ Code OSS DB save / load ------------------

  async loadCodeOssDb(type: typeof VSCode | typeof Positron) {
    return this.execute<ZodCodeOssDbResult>(
      WORKSPACES(type === VSCode ? "load_vscode_state" : "load_positron_state"),
      {
        method: "GET",
        headers: {
          "Content-Type": "application/json"
        }
      },
      zodSchemaCodeOssDbResult
    )
  }
}
