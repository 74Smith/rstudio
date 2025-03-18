import { z, ZodType } from "zod"
import { FieldSchema, FieldSchemaType, FieldSchemaValue, ValidationError } from "./api"
import { DraftField } from "./utils"

const validators: Record<FieldSchemaType, Record<string, ZodType> | undefined> = {
  string: {
    required: z.string({ required_error: "String is required." }).min(1, "String is required.")
  },
  boolean: { required: z.boolean({ required_error: "Boolean is required." }) },
  int: { required: z.number({ required_error: "Number is required." }) },
  float: { required: z.number({ required_error: "Number is required." }) },
  path: {},
  uri: {},
  enum: {},
  "string-list": {
    required: z.array(
      z.string({ required_error: "At least one string is required." }).min(1, "At least one string is required."),
      { required_error: "At least one string is required." }
    )
  },
  complex: {},
  dict: {}
}

interface ApplyAndValidateOptions {
  remove?: boolean
  dirty?: boolean
}

export function applyAndValidate(
  field: DraftField,
  schema: FieldSchema,
  value: FieldSchemaValue,
  options: ApplyAndValidateOptions = {}
): DraftField {
  const errors: ValidationError[] = []
  Object.entries(schema.constraints ?? {}).forEach(([key, enabled]) => {
    if (enabled) {
      const validator = validators[schema.type]?.[key]
      if (validator) {
        const result = validator.safeParse(value ?? undefined) // TODO: If we null-ish coalesce from null back to undefined, required works better
        if (!result.success) {
          errors.push({ level: "error", message: result.error.issues[0].message })
        }
      }
    }
  })

  return {
    ...field,
    errors: errors.length > 0 ? errors : undefined,
    dirty: options.dirty === true ? true : false,
    remove: options.remove === true ? true : false,
    value
  }
}
