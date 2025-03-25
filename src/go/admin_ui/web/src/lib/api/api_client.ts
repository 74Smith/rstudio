import { BadRequestError, HttpError } from "./errors"
import { Config, ConfigSchema, ServerStatus } from "./types"

const API_PREFIX = import.meta.env.VITE_CONFIG_API_PATH_PREFIX ?? "/api/dev/"

export type ApiPaths = ["schema", "validate", "values", "status"]

export type ApiPath = ApiPaths[number]

export function API(path: ApiPath) {
  return `${API_PREFIX}${path}`
}

export class ApiClient {
  /**
   * API call to fetch the Schema
   */
  async fetchSchema(): Promise<ConfigSchema> {
    try {
      const response = await fetch(API("schema"))

      const json = (await response.json()) as ConfigSchema
      return json
    } catch (e) {
      if (e instanceof HttpError) {
        throw e
      }

      throw new HttpError()
    }
  }

  /**
   * API call to fetch the Config
   */
  async fetchConfig(): Promise<Config> {
    try {
      const response = await fetch(API("values"))

      const json = (await response.json()) as Config
      return json
    } catch (e) {
      if (e instanceof HttpError) {
        throw e
      }

      throw new HttpError()
    }
  }

  /**
   * API call to fetch the Config
   */
  async fetchStatus(): Promise<ServerStatus> {
    try {
      const response = await fetch(API("status"))

      const json = (await response.json()) as ServerStatus
      return json
    } catch (e) {
      if (e instanceof HttpError) {
        throw e
      }

      throw new HttpError()
    }
  }

  /**
   * API call to validate the Config
   *
   * @param config
   * @returns the new Config
   * @throws
   */
  async validateConfig(config: Config): Promise<Config> {
    try {
      const response = await fetch(API("validate"), {
        method: "POST",
        headers: {
          "Content-Type": "application/json"
        },
        body: JSON.stringify(config)
      })

      // On success, persist results
      const json = (await response.json()) as Config
      if (response.ok) {
        return json
      } else if (response.status >= 400 && response.status < 500) {
        throw new BadRequestError(json)
      } else {
        throw new HttpError(json)
      }
    } catch (e) {
      if (e instanceof HttpError) {
        throw e
      }

      throw new HttpError()
    }
  }

  /**
   * API call to save the Config
   *
   * @param config
   * @returns the new Config
   * @throws
   */
  async saveConfig(config: Config): Promise<Config> {
    try {
      const response = await fetch(API("values"), {
        method: "POST",
        headers: {
          "Content-Type": "application/json"
        },
        body: JSON.stringify(config)
      })

      // On success, persist results
      const json = (await response.json()) as Config
      if (response.ok) {
        return json
      } else if (response.status >= 400 && response.status < 500) {
        throw new BadRequestError(json)
      } else {
        throw new HttpError(json)
      }
    } catch (e) {
      if (e instanceof HttpError) {
        throw e
      }

      throw new HttpError()
    }
  }
}
