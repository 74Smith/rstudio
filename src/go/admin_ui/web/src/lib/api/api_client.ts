import { ZodSchema } from "zod"
import { BadRequestError, ConflictError, HttpError, UnauthorizedError } from "./errors"
import { Config, ConfigSchema, ServerStatus, zodSection, zodSectionSchema } from "./types"
import { env } from "@/env"

const API_PREFIX = env.PUBLIC_CONFIG_API_PATH_PREFIX

export type ApiPaths = ["schema", "validate", "values", "status", "reload"]

export type ApiPath = ApiPaths[number]

export function API(path: ApiPath) {
  return `${API_PREFIX}${path}`
}

export class ApiClient {
  onUnauthorized?: () => void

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
      headers: { "Content-Type": "application/json", Accept: "application/json" },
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

      // 409: Conflict
      if (response.status === 409) {
        throw new ConflictError(json)
      }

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
   * API call to fetch the Schema
   */
  async fetchSchema(): Promise<ConfigSchema> {
    return this.execute(API("schema"), undefined, zodSectionSchema)
  }

  /**
   * API call to fetch the Config
   */
  async fetchConfig(): Promise<Config> {
    return this.execute(API("values"), undefined, zodSection)
  }

  /**
   * API call to fetch the Config
   */
  async fetchStatus(): Promise<ServerStatus> {
    return this.execute(API("status"))
  }

  /**
   * API call to validate the Config
   *
   * @param config
   * @returns the new Config
   * @throws
   */
  async validateConfig(config: Config): Promise<Config> {
    return this.execute(
      API("validate"),
      {
        method: "POST",
        body: JSON.stringify(config)
      },
      zodSection,
      // This endpoint returns a 400 status code if the Config is not valid. The
      // frontend does not treat this path any differently than a 200, so we
      // treat it identically. If a caller of this function needs to know if
      // there are errors, it can inspect the returned Config for errors.
      (code) => code === 400
    )
  }

  /**
   * API call to save the Config
   *
   * @param config
   * @returns the new Config
   * @throws
   */
  async saveConfig(config: Config): Promise<Config> {
    return this.execute(
      API("values"),
      {
        method: "POST",
        body: JSON.stringify(config)
      },
      zodSection
    )
  }

  async deployConfig(): Promise<Config> {
    return this.execute(API("reload"), {
      method: "POST"
    })
  }
}
