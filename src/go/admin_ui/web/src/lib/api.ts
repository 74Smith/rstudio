const API_PREFIX = "/api/v1/"

export type ApiPaths = ["schema", "validate", "values", "status"]

export type ApiPath = ApiPaths[number]

export function API(path: ApiPath) {
  return `${API_PREFIX}${path}`
}

export interface ConfigSchema {
  name: string
  key: string
  sections: SectionSchema[]
}

export interface SourceSchema {
  type: string
  value: string
}

// Type of autocomplete for the field
// uri - GET request to the URI to get the list of autocomplete values
// key - Dot notated key to get the list of autocomplete values
export type SchemaAutocompleteType = "uri" | "key"

export interface AutoComplete {
  type?: SchemaAutocompleteType // Type of autocomplete for the section key
  value?: string // URI or method name to get the list of autocomplete values
}

export interface SectionSchema {
  name: string
  key: string // If multi-valued, the key defined in the schema is a placeholder
  source?: SourceSchema[]
  description?: string
  sections?: SectionSchema[]
  autoComplete?: AutoComplete
  multiValued?: boolean // True if Section has fields and can repeat multiple times
  fields?: FieldSchema[]
}

export type FieldSchemaType =
  | "string"
  | "boolean"
  | "int"
  | "float"
  | "path"
  | "uri"
  | "enum"
  | "string-list"
  | "complex"
export type FieldSchemaValue = string | boolean | number | string[] | null | undefined

export interface FieldConstraints {
  required?: boolean
}

export interface FieldSchema {
  name: string
  description: string
  type: FieldSchemaType
  default: FieldSchemaValue
  constraints?: FieldConstraints
  locked?: boolean
  source?: SourceSchema[]
  autoComplete?: AutoComplete
}

export interface Field {
  version: string | null // the version property may be null if the field does not yet exist
  value: FieldSchemaValue // pass in null to explicitly clear a field
}

export interface Section {
  [key: string]: Field | Section | null // pass in null to delete a section (if allowed)
}

export type Config = Section

export interface ValidationError {
  level: "error" | "warning" | "info"
  message: string
}
type FieldError = Field & {
  // the value property is the field value that caused the error
  errors: ValidationError[]
}
interface SectionError {
  [key: string]: FieldError | SectionError
}
export type ValidationResult = Record<string, SectionError>

export type ProcessStatus = "active" | "inactive" | "error"
export interface ServerStatus {
  workbench: ProcessStatus
  launcher: ProcessStatus
}

const levels = {
  error: 0,
  warning: 1,
  info: 2
} as const

export function sortErrors(errors: ValidationError[]) {
  return errors.toSorted((a, b) => levels[a.level] - levels[b.level])
}

export class HttpError extends Error {
  status = 500
  details?: unknown

  constructor(details?: unknown) {
    super("Http error")
    this.name = "HttpError"
    this.details = details
  }
}

export class BadRequestError extends HttpError {
  status = 400
  details?: unknown

  constructor(details?: unknown) {
    super("Bad request")
    this.name = "BadRequestError"
    this.details = details
  }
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
  async validateConfig(config: Config): Promise<void> {
    try {
      const response = await fetch(API("validate"), {
        method: "POST",
        headers: {
          "Content-Type": "application/json"
        },
        body: JSON.stringify(config)
      })

      // On success, persist results
      if (response.ok) {
        return
      }

      const json = (await response.json()) as ValidationResult
      throw new BadRequestError(json)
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
        method: "PUT",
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
