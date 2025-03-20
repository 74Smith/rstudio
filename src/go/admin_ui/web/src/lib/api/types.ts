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
  source?: string
  description?: string
  sections?: SectionSchema[]
  constraints?: ConstraintSchema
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
  | "dict"

export type FieldSchemaValue = string | boolean | number | string[] | [string, string][] | null | undefined

// For dicts, the constraints apply to the values.
// To specify constraints for dict keys, see dictKey.
export interface ConstraintSchema {
  fromUri?: string // GET request to URI to get list of allowed values
  fromConfig?: string // Dot-notated key to get list of allowed values from the config
  fromSections?: string // Dot-notated key to get list of allowed values from section titles in the config
  inList?: string[] // List of allowed values
  minimum?: number // Allowed values are >= minimum
  maximum?: number // Allowed values are <= maximum
  pattern?: string
  exclusiveMinimum?: number // Allowed values are > minimum
  exclusiveMaximum?: number // Allowed values are < maximum
  required?: boolean // Do not allow blank values
  dictKey?: ConstraintSchema // Specify constraints for dictionary keys
}

export interface FieldSchema {
  name: string
  description: string
  locked?: boolean
  source?: SourceSchema[]
  constraints?: ConstraintSchema
  type: FieldSchemaType
  default: FieldSchemaValue
}

export interface Field {
  key: string
  rename?: string // only POSTed during field renames
  errors?: ValidationError[]
  remove?: boolean // used during updates to mark field for clearing
  version: string | null // the version property may be null if the field does not yet exist
  value: FieldSchemaValue | null // pass in null to explicitly clear a field
}
export interface Section {
  key: string // server can generate random values if necessary
  rename?: string // human-readable name, fallback to key if not defined
  errors?: ValidationError[]
  remove?: boolean // used during updates to mark section for clear
  sections?: Section[]
  fields?: Field[]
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
