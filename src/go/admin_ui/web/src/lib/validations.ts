import { z, ZodType } from "zod"
import { FieldSchema, FieldSchemaType, FieldSchemaValue, PatternConstraint, ValidationError } from "./api"
import { diffNode } from "./diff"
import { store } from "./store"
import { DraftField, DraftSection, findDraftSection } from "./utils"

const MESSAGES = {
  duplicateSectionKey: "Section name must be unique. Choose a different name or remove the duplicate section.",
  invalidKey: "Invalid key",
  required: "Field is required.",
  invalidNumber: "A valid number is required"
}

// eslint-disable-next-line @typescript-eslint/no-explicit-any
export const validators: Record<FieldSchemaType, Record<string, (value?: any) => ZodType> | undefined> = {
  string: {
    required: () => z.string({ required_error: MESSAGES.required }).min(1, MESSAGES.required),
    pattern: (pattern: PatternConstraint) =>
      z
        .string()
        .refine(
          (value) =>
            value === ""
              ? true // Ignore empty strings
              : RegExp(pattern.regexp).test(value),
          { message: pattern.error }
        )
        .optional()
  },
  boolean: { required: () => z.boolean({ required_error: MESSAGES.required }) },
  int: {
    required: () =>
      z
        .number({ required_error: MESSAGES.required })
        .int({ message: MESSAGES.required })
        .safe({ message: MESSAGES.required }),
    exclusiveMinimum: (value: number) =>
      z.optional(z.number({ required_error: MESSAGES.required }).safe({ message: MESSAGES.required }).gt(value)),
    exclusiveMaximum: (value: number) =>
      z.optional(z.number({ required_error: MESSAGES.required }).safe({ message: MESSAGES.required }).lt(value)),
    minimum: (value: number) =>
      z.optional(z.number({ required_error: MESSAGES.required }).safe({ message: MESSAGES.required }).min(value)),
    maximum: (value: number) =>
      z.optional(z.number({ required_error: MESSAGES.required }).safe({ message: MESSAGES.required }).max(value))
  },
  float: {
    required: () => z.number({ required_error: MESSAGES.required }).safe({ message: MESSAGES.required }),
    exclusiveMinimum: (value: number) =>
      z.optional(z.number({ required_error: MESSAGES.required }).safe({ message: MESSAGES.required }).gt(value)),
    exclusiveMaximum: (value: number) =>
      z.optional(z.number({ required_error: MESSAGES.required }).safe({ message: MESSAGES.required }).lt(value)),
    minimum: (value: number) =>
      z.optional(z.number({ required_error: MESSAGES.required }).safe({ message: MESSAGES.required }).min(value)),
    maximum: (value: number) =>
      z.optional(z.number({ required_error: MESSAGES.required }).safe({ message: MESSAGES.required }).max(value))
  },
  path: {},
  uri: {},
  enum: {},
  "string-list": {
    required: () =>
      z.array(z.string({ required_error: MESSAGES.required }).min(1, MESSAGES.required), {
        required_error: MESSAGES.required
      }),
    fromSections: (key: string) => {
      const section = findDraftSection(store.getState().config, key.split("."))
      const allowedValues = section?.sections?.map((s) => s.key)

      // Referenced section does not exist
      if (!allowedValues) {
        return z.any()
      }

      // Referenced section is empty
      if (allowedValues.length === 0) {
        return z.any()
      }

      // we can safely assume that allowedValues is not empty here because of the above check
      // and zod's enum type requires at least one value in the array
      return z.array(z.enum(allowedValues as [string, ...string[]])).optional()
    },
    pattern: (pattern: PatternConstraint) =>
      z.array(
        z
          .string()
          .refine(
            (value) =>
              value === ""
                ? true // Ignore empty strings
                : RegExp(pattern.regexp).test(value),
            { message: pattern.error }
          )
          .optional()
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

  if (schema.type === "float") {
    const floatSchema = z
      .number({ required_error: MESSAGES.invalidNumber })
      .safe({ message: MESSAGES.invalidNumber })
      .nullish()
    const result = floatSchema.safeParse(value)
    if (result.error) {
      errors.push({ type: "constraint", level: "error", message: result.error.issues[0].message })
    }
  } else if (schema.type === "int") {
    const intSchema = z
      .number({ required_error: MESSAGES.invalidNumber })
      .int({ message: MESSAGES.invalidNumber })
      .safe({ message: MESSAGES.invalidNumber })
      .nullish()
    const result = intSchema.safeParse(value)
    if (result.error) {
      errors.push({ type: "constraint", level: "error", message: result.error.issues[0].message })
    }
  }

  if (errors.length === 0) {
    Object.entries(schema.constraints ?? {}).forEach(([key, enabled]) => {
      if (enabled !== undefined) {
        const validator = validators[schema.type]?.[key]?.(enabled)
        if (validator) {
          const result = validator.safeParse(value ?? undefined) // TODO: If we null-ish coalesce from null back to undefined, required works better
          if (!result.success) {
            // TODO: return proper error types
            errors.push({ type: "constraint", level: "error", message: result.error.issues[0].message })
          }
        }
      }
    })
  }

  const changed: DraftField = {
    ...field,
    errors,
    remove: options.remove === true ? true : false,
    value
  }
  // calculate dirty after all other potential changes have been applied
  changed.dirty = options.dirty === true ? true : diffNode(changed).length > 0
  return changed
}

/**
 * Rename a section.
 *
 * NOTE: This function uses a hard-coded regexp for validating the Section name.
 * This value will likely not generalize to every section, but should be
 * sufficient for now.
 */
export function renameSection(section: DraftSection, value: string): DraftSection {
  const changed = { ...section, rename: value }

  // Ensure the section key contains valid characters
  const schema = z.string().regex(/^(\*|@?[\d\w-]+)$/)
  const parsed = schema.safeParse(value)
  if (parsed.error) {
    changed.errors = [{ type: "constraint", level: "error", message: MESSAGES.invalidKey }]
  } else {
    changed.errors = []
  }
  changed.dirty = diffNode(changed).length > 0

  // Ensure the section key is unique
  const parent = store.getState().getParent(section)
  if (
    parent?.sections?.some(
      (s) =>
        s.cid != changed.cid && // Ignore itself
        ((s.rename && s.rename === value) ?? // Prefer `rename` key if it exists.
          (!s.rename && s.key === value)) // Fallback to `key` if section is not renamed.
    )
  ) {
    changed.errors = [
      {
        type: "duplicate_key",
        level: "error",
        message: MESSAGES.duplicateSectionKey
      }
    ]
  }
  return changed
}

/**
 * This function will check its children for duplicate keys. If there are no
 * duplicates, it'll filter out any `duplicate_key` errors the section has.
 *
 * This is not the prettiest solution, but it works for the specific case where
 * a user adds a Section with a duplicate key, validates via the API, and then
 * goes back and removes the duplicate section.
 */
export function clearDuplicateKeyErrorsIfNone(section: DraftSection) {
  // Ensure the section key is unique
  const keys = section.sections?.filter((s) => s.cid !== section.cid).map((s) => s.rename ?? s.key)
  const keySet = new Set(keys)
  if (keySet.size === keys?.length) {
    return {
      ...section,
      errors: section.errors.filter((e) => e.type !== "duplicate_key")
    }
  }
  return section
}
