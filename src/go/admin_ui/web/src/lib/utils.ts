import { clsx, type ClassValue } from "clsx"
import { twMerge } from "tailwind-merge"
import { v4 as uuidv4 } from "uuid"
import {
  Config,
  Field,
  FieldSchema,
  FieldSchemaType,
  FieldSchemaValue,
  Section,
  SectionSchema,
  ValidationError
} from "./api"
import { store } from "./store"
import { diffNode } from "./diff"

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

export interface DraftNode {
  cid: string
  type: "field" | "section"
  key: string
  version?: string
  remove?: boolean
  rename?: string
  dirty?: boolean
  source?: DraftNode
  schema: FieldSchema | SectionSchema
  errors: ValidationError[]
}

export type DraftField = Omit<DraftNode, "type" | "value"> & {
  type: "field"
  schema: FieldSchema
  source?: DraftField
  value: FieldSchemaValue
}
export type DraftSection = Omit<DraftNode, "type" | "value"> & {
  type: "section"
  schema: SectionSchema
  source?: DraftSection
  fields?: DraftField[]
  sections?: DraftSection[]
  autoFocus?: boolean
}
export type DraftConfig = DraftSection

export function filterNotNull<T>(x: T | null): x is T {
  return x !== null
}

export function filterDefined<T>(x: T | undefined): x is T {
  return x !== undefined
}

export function filterNotBlank<T>(x: T | undefined): x is T {
  return x !== ""
}

export function isDraftSection(section?: DraftNode): section is DraftSection {
  if (!section) {
    return false
  }

  return section.type === "section"
}

export function isDraftField(field?: DraftNode): field is DraftField {
  if (!field) {
    return false
  }

  return field.type === "field"
}

export function schemaNodeIsSection(node?: SectionSchema | FieldSchema): node is SectionSchema {
  if (!node) {
    return false
  }
  return "sections" in node || "fields" in node
}

export function schemaNodeIsField(node?: SectionSchema | FieldSchema): node is FieldSchema {
  if (!node) {
    return false
  }
  return "type" in node
}

export function isSection(node: Field | Section): node is Section {
  return "sections" in node || "fields" in node
}

export function isField(node: Field | Section): node is Field {
  return "type" in node
}

export function buildField(
  value: Partial<DraftField> & Pick<DraftField, "key" | "schema" | "value" | "version">,
  addSource = false
): DraftField {
  const field: DraftField = {
    errors: [],
    dirty: false,
    cid: uuidv4(),
    type: "field",
    ...value
  }

  if (addSource) {
    field.source = { ...field }
  }

  return field
}

export function buildSection(value: Partial<DraftSection> & Pick<DraftNode, "key" | "schema">): DraftSection {
  const section: DraftSection = {
    errors: [],
    dirty: false,
    cid: uuidv4(),
    type: "section",
    ...value
  }

  return section
}

/**
 * Combine a Config and SectionSchema into a DraftSection.
 */
export function mapSection(config: Config, schema: SectionSchema): DraftSection {
  const newSection = buildSection({
    ...config,
    schema,
    fields: undefined,
    sections: undefined
  })

  newSection.fields =
    schema.fields
      ?.map((fieldSchema) => {
        const field = config.fields?.find((s) => s.key === fieldSchema.name)

        // If there is no Field, we'll build a stub
        if (!field) {
          return buildField({
            key: fieldSchema.name,
            schema: fieldSchema,
            value: null
          })
        }
        return buildField({ ...field, schema: fieldSchema }, true)
      })
      .filter(filterNotNull) ?? []

  newSection.sections =
    schema.sections
      ?.flatMap((sectionSchema) => {
        const section = config.sections?.find((s) => s.key === sectionSchema.key)

        // If we cannot find the Section, it is either unset or a multi-valued Section.
        if (!section) {
          if (sectionSchema.multiValued) {
            if (config.sections) {
              return config.sections.map((x) => mapSection(x, sectionSchema))
            } else {
              return null
            }
          } else {
            // Build a stub
            return buildSection({
              key: sectionSchema.key,
              schema: sectionSchema,
              fields: [],
              sections: []
            })
          }
        }

        return mapSection(section, sectionSchema)
      })
      .filter(filterNotNull) ?? []

  // We must defer setting the source until after the DraftSection is fully
  // built.
  newSection.source = { ...newSection }

  return newSection
}

export function findDraftField(data: DraftNode, keys: string[]) {
  const field = findDraft(data, keys)
  if (isDraftField(field)) {
    return field
  }
}

export function findDraftSection(data: DraftNode, keys: string[]) {
  const section = findDraft(data, keys)
  if (isDraftSection(section)) {
    return section
  }
}

/**
 * Find target node from a root draftNode given a path of keys.
 */
export function findDraft(config: DraftNode, keys: string[]): DraftNode | undefined {
  const targetKey = config.rename ?? config.key
  if (keys.length === 1 && keys[0] === targetKey) {
    return config
  }

  if (keys[0] !== targetKey) {
    return
  }

  // Section
  if (isDraftSection(config)) {
    if (config.fields) {
      for (const item of config.fields) {
        const found = findDraft(item, keys.slice(1))
        if (found) {
          return found
        }
      }
    }
    if (config.sections) {
      for (const item of config.sections) {
        const found = findDraft(item, keys.slice(1))
        if (found) {
          return found
        }
      }
    }
  }
}

function schemaNodeKey(node: SectionSchema | FieldSchema): string {
  if (schemaNodeIsSection(node)) {
    return node.key
  }
  return node.name
}

function multiValued(node: SectionSchema | FieldSchema): boolean {
  if (schemaNodeIsSection(node)) {
    return node.multiValued ?? false
  }
  return false
}

export function findSchemaNode(
  data: SectionSchema | FieldSchema,
  keys: string[]
): SectionSchema | FieldSchema | undefined {
  if (keys.length === 1 && keys[0] === schemaNodeKey(data)) {
    return data
  }

  if (!multiValued(data) && keys[0] !== schemaNodeKey(data)) {
    return
  }

  if (!schemaNodeIsSection(data)) {
    return
  }

  if (data.sections?.length || data.fields?.length) {
    for (const item of [...(data.sections ?? []), ...(data.fields ?? [])]) {
      const found = findSchemaNode(item, keys.slice(1))
      if (found) {
        return found
      }
    }
  }
}

/**
 * Transform the DraftConfig type to a Config type.
 *
 * The transformation will only include nodes that are marked in the `dirtyKeys`
 * parameter. If no `dirtyKeys` parameter is given, all values are included.
 *
 * The transformation also strips `null` values with `null` versions. These are
 * fields that have been added by the UI and later removed. They are not needed
 * in the API request bodies.
 */
export const mapDraftConfigToRequestBody = mapDraftSectionToRequestBody

function mapDraftFieldToRequestBody(field: DraftField): Field | undefined {
  const dirty = diffNode(field).length > 0
  if (import.meta.env.MODE !== "test" && !!field.dirty !== dirty) {
    console.warn(
      `stored dirty state for "${field.rename ?? field.key}" is inconsistent with its current computed state`
    )
  }

  if (!(dirty || field.dirty)) {
    return
  }

  if (field.version === undefined && field.value === null) {
    return
  }

  let value = field.value
  if (field.schema.type === "string-list") {
    value = (field.value as string[]).filter((x) => x !== "")
  }

  return {
    key: field.key,
    value,
    ...(field.version && { version: field.version }),
    ...(field.remove && { remove: field.remove }),
    ...(field.rename && { rename: field.rename })
  }
}

function mapDraftSectionToRequestBody(section: DraftSection): Config | undefined {
  const body: Config = {
    key: section.key,
    version: section.version
  }

  const hasDiffs = diffNode(section).length

  const fields = section.fields?.map((f) => mapDraftFieldToRequestBody(f)).filter(filterDefined)
  const sections = section.sections?.map((s) => mapDraftSectionToRequestBody(s)).filter(filterDefined)

  const dirty = !!fields?.length || !!sections?.length || hasDiffs

  if (import.meta.env.MODE !== "test" && !!section.dirty !== dirty) {
    console.warn(
      `stored dirty state "${section.rename ?? section.key}" is inconsistent with its current computed state`
    )
  }

  if (!(dirty || section.dirty)) {
    return
  }

  if (fields?.length) {
    body.fields = fields
  }

  if (sections?.length) {
    body.sections = sections
  }

  if (section.remove) {
    body.remove = section.remove
  }
  if (section.rename) {
    body.rename = section.rename
  }

  return body
}

// decorative use only
export function fieldValueToString(type: FieldSchemaType, value: FieldSchemaValue): string {
  if (typeof value === "undefined" || value === null) {
    return "Unset"
  }

  switch (type) {
    case "float": {
      const str = (value as number).toString()
      if (!str.includes(".")) {
        return `${str}.0`
      }
      return str
    }
    case "int":
      return Math.floor(value as number).toString()
    case "boolean":
      return (value as boolean) ? "On" : "Off"
    case "string-list": {
      const result = (value as string[]).join(", ")
      return result ? result : "Unset"
    }
    default:
      return value ? String(value) : "Unset"
  }
}

export function traverse(config: DraftNode, predicate: (node: DraftNode) => boolean): DraftNode[] {
  const results: DraftNode[] = []

  if (predicate(config)) {
    results.push(config)
  }

  if (isDraftSection(config)) {
    config.sections?.forEach((section) => {
      const r = traverse(section, predicate)
      results.push(...r)
    })

    config.fields?.forEach((field) => {
      const r = traverse(field, predicate)
      results.push(...r)
    })
  }

  return results
}

export function nodeTitle(target: DraftNode): string {
  return isDraftSection(target)
    ? (target.rename ?? (target.schema.multiValued ? target.key : target.schema.name))
    : target.key
}

/**
 * Returns the DraftSection title with a breadcrumb of parent titles. The
 * breadcrumb omits the root DraftSection.
 */
export const findTitle = (node: DraftNode, stop?: DraftNode): string => {
  const targetTitle = nodeTitle(node)

  // If there is a parent title, prepend it. However, we stop if there is no
  // grandparent because we don't want to include the root node.

  const parent = store.getState().getParent(node)
  const grandparent = parent && store.getState().getParent(parent)

  if (parent && grandparent) {
    if (parent.cid === stop?.cid || node.cid === stop?.cid) {
      return targetTitle
    }

    const parentTitle = findTitle(parent, stop)
    if (parentTitle) {
      return `${parentTitle} : ${targetTitle}`
    }
  }

  // Find parent title
  return targetTitle
}

/**
 * Call callback if it has been N seconds since last call.
 *
 * Last call time is stored in localStorage as milliseconds since last call.
 */
export function callIfHasBeenNSeconds(key: string, timeout: number, callback: () => void) {
  // Get the last reload time from localStorage
  const item = window.localStorage.getItem(key)

  if (item) {
    const lastReload = new Date(parseInt(item, 10)).getTime()
    const now = new Date().getTime()

    // Check if the time is more than `timeout` seconds ago
    if (now - lastReload > 1_000 * timeout) {
      window.localStorage.setItem(key, now.toString())
      callback()
      return
    }
    return
  }

  window.localStorage.setItem(key, new Date().getTime().toString())
  callback()
}
