import { z } from "zod"

export type ConfigSchema = SectionSchema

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
  docUrl?: string
  docUrlLabel?: string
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

export type FieldSchemaValue = string | boolean | number | string[] | [string, string][] | null

export interface PatternConstraint {
  regexp: string
  error: string
}

// For dicts, the constraints apply to the values.
// To specify constraints for dict keys, see dictKey.
export interface ConstraintSchema {
  fromUri?: string // GET request to URI to get list of allowed values
  fromConfig?: string // Dot-notated key to get list of allowed values from the config
  fromSections?: string // Dot-notated key to get list of allowed values from section titles in the config
  inList?: string[] // List of allowed values
  minimum?: number // Allowed values are >= minimum
  maximum?: number // Allowed values are <= maximum
  pattern?: PatternConstraint
  exclusiveMinimum?: number // Allowed values are > minimum
  exclusiveMaximum?: number // Allowed values are < maximum
  required?: boolean // Do not allow blank values
  dictKey?: ConstraintSchema // Specify constraints for dictionary keys
}

export interface FieldSchema {
  name: string
  description: string
  locked?: boolean
  secure?: boolean
  source?: SourceSchema[]
  constraints?: ConstraintSchema
  type: FieldSchemaType
  default: FieldSchemaValue
}

export interface ValidationError {
  level: "error" | "warning" | "info"
  message: string
  type: "any" | "version_mismatch" | "constraint" | "unrecognized_key" | "duplicate_key" | "invalid_type"
}

export interface Field {
  key: string
  rename?: string // only POSTed during field renames
  errors?: ValidationError[]
  remove?: boolean // used during updates to mark field for removal from storage
  version?: string // the version property is omitted if the field does not yet exist in storage
  value: FieldSchemaValue | null
  cid?: string
}
export interface Section {
  key: string // server can generate random values if necessary
  rename?: string // human-readable name, fallback to key if not defined
  errors?: ValidationError[]
  remove?: boolean // used during updates to mark section (and all its fields) for removal from storage
  version?: string // the version property is omitted if the section does not yet exist in storage
  sections?: Section[]
  fields?: Field[]
  cid?: string
}

export type Config = Section

export type ProcessStatus = "active" | "inactive" | "error"
export interface ServerStatus {
  workbench: ProcessStatus
  launcher: ProcessStatus
}

const zodConstraintSchema = z.object({
  fromUri: z.string().optional(),
  fromConfig: z.string().optional(),
  fromSections: z.string().optional(),
  inList: z.array(z.string()).optional(),
  minimum: z.number().optional(),
  maximum: z.number().optional(),
  pattern: z
    .object({
      regexp: z.string(),
      error: z.string()
    })
    .optional(),
  exclusiveMinimum: z.number().optional(),
  exclusiveMaximum: z.number().optional(),
  required: z.boolean().optional(),
  dictKey: z.any().optional()
})

const zodFieldTypeSchema = z.enum([
  "string",
  "boolean",
  "int",
  "float",
  "path",
  "uri",
  "enum",
  "string-list",
  "complex",
  "dict"
])

const zodFieldSchema = z.object({
  name: z.string(),
  description: z.string(),
  type: zodFieldTypeSchema,
  default: z.any(),
  locked: z.boolean().optional(),
  source: z.boolean().optional(),
  constraints: zodConstraintSchema.optional()
})

const zodBaseSectionSchema = z.object({
  name: z.string(),
  key: z.string(),
  description: z.string().optional(),
  fields: z.array(zodFieldSchema).optional(),
  constraints: z.object({}).optional(),
  multiValues: z.boolean().optional()
})

type ZodSectionSchema = z.infer<typeof zodBaseSectionSchema> & {
  sections?: ZodSectionSchema[]
}

export const zodSectionSchema: z.ZodType<ZodSectionSchema> = zodBaseSectionSchema.extend({
  sections: z.lazy(() => zodSectionSchema.array().optional())
})

const zodError = z.object({
  level: z.string(),
  message: z.string(),
  type: z.string()
})

export const zodField = z.object({
  key: z.string(),
  rename: z.string().optional(),
  errors: z.array(zodError).optional(),
  remove: z.boolean().optional(),
  version: z.string().optional(),
  value: z.any()
})

export const zodBaseSection = z.object({
  key: z.string(),
  rename: z.string().optional(),
  errors: z.array(zodError).optional(),
  remove: z.boolean().optional(),
  fields: z.array(zodField).optional(),
  version: z.string().optional()
})

type ZodSection = z.infer<typeof zodBaseSection> & {
  sections?: ZodSection[]
}

export const zodSection: z.ZodType<ZodSection> = zodBaseSection.extend({
  sections: z.lazy(() => zodSection.array().optional())
})
