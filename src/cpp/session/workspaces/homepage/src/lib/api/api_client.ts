import { ZodSchema } from "zod"
import { BadRequestError, HttpError, UnauthorizedError } from "./errors"
import { type Model, zodModel } from "./types"
import { env } from "@/env"

const API_PREFIX = env.PUBLIC_CONFIG_API_PATH_PREFIX

type ApiPaths = ["model"]

type ApiPath = ApiPaths[number]

function API(path: ApiPath) {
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
  async fetchModel(): Promise<Model> {
    return this.execute(API("model"), undefined, zodModel)
  }
}
