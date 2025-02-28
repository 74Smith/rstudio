export const API_PREFIX = "/api/v1/"

export const ApiPaths = ["auth/login", "config/schema", "config/values"] as const

export type ApiPath = (typeof ApiPaths)[number]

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
export type FieldSchemaValue = string | boolean | number | string[] | null

export interface FieldSchema {
  name: string
  description: string
  type: FieldSchemaType
  default: FieldSchemaValue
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

export type Config = Record<string, Section>

export interface ValueError {
  level: "error" | "warning" | "info"
  message: string
}

export function sortErrors(errors: ValueError[]) {
  const levels = new Map<ValueError["level"], number>([
    ["error", 0],
    ["warning", 1],
    ["info", 2]
  ])
  return errors.sort((a, b) => (levels.get(a.level) ?? 0) - (levels.get(b.level) ?? 0))
}
