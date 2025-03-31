import { Field, Section, ValidationError } from "./api"
import { DraftNode, isDraftSection, isSection } from "./utils"

function getErrors(validation: Section | Field, path: string[] = []): Map<string, ValidationError[]> {
  const errors = new Map<string, ValidationError[]>()
  const currentPath = [...path, validation.key]

  const joined = currentPath.join(".")
  const existing = errors.get(joined) ?? []
  // always do this. No errors property means clear the errors
  existing.push(...(validation.errors ?? []))
  errors.set(joined, existing)

  if (isSection(validation)) {
    for (const section of validation.sections ?? []) {
      const sectionErrors = getErrors(section, currentPath)
      for (const [key, value] of sectionErrors) {
        errors.set(key, value)
      }
    }
    for (const field of validation.fields ?? []) {
      const fieldErrors = getErrors(field, currentPath)
      for (const [key, value] of fieldErrors) {
        errors.set(key, value)
      }
    }
  }
  return errors
}

function traverse<T extends DraftNode>(node: T, errors: Map<string, ValidationError[]>, parent: string[] = []): T {
  const path = [...parent, node.rename ?? node.key]
  const newNode = { ...node }
  const joined = path.join(".")
  const found = errors.get(joined)
  if (found) {
    newNode.errors = found
    errors.delete(joined)
  }
  if (isDraftSection(newNode)) {
    newNode.sections = newNode.sections?.map((section) => traverse(section, errors, path))
    newNode.fields = newNode.fields?.map((field) => traverse(field, errors, path))
  }
  return newNode
}

/**
 * Merges the validation errors into the draft.
 *
 * The algorithm first creates a map of node paths to validation errors by traversing
 * the validation result object. Then it traverses the draft node and adds the validation errors
 * to the corresponding node. This means all metadata on the original node in the draft are
 * preserved to allow the user to correct errors without losing all of their changes.
 *
 * the only operation that overwrites the draft is successful save.
 *
 * This function creates a new tree of references without mutating the input.
 */
export function mergeValidate<T extends DraftNode>(
  validation: Section | Field,
  node: T,
  errors = new Map<string, ValidationError[]>()
): T {
  errors = getErrors(validation)

  return traverse(node, errors)
}
