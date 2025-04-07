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

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

export interface DraftNode {
  cid: string
  type: "field" | "section"
  key: string
  version?: string | null
  remove?: boolean
  rename?: string
  dirty?: boolean
  parent?: () => DraftSection
  source?: DraftNode
  schema: FieldSchema | SectionSchema
  errors?: ValidationError[]
}

export type DraftField = Omit<DraftNode, "type" | "value" | "version"> & {
  type: "field"
  schema: FieldSchema
  source?: DraftField
  value: FieldSchemaValue
  version: Field["version"]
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

export function buildField(value: Omit<DraftField, "cid" | "type">, addSource = false): DraftField {
  const field: DraftField = {
    dirty: false,
    ...value,
    cid: uuidv4(),
    type: "field"
  }

  if (addSource) {
    field.source = { ...field }
  }

  return field
}

export function buildSection(value: Omit<DraftSection, "cid" | "type">): DraftSection {
  const section: DraftSection = {
    dirty: false,
    ...value,
    cid: uuidv4(),
    type: "section"
  }

  return section
}

/**
 * Combine a Config and SectionSchema into a DraftSection.
 */
export function mapSection(config: Config, schema: SectionSchema, parent?: DraftSection): DraftSection {
  const newSection = buildSection({
    ...config,
    schema,
    fields: undefined,
    sections: undefined
  })

  // > Immer assumes your state to be a unidirectional tree. That is, no object
  // > should appear twice in the tree, there should be no circular references.
  // > There should be exactly one path from the root to any node of the tree.
  // > https://immerjs.github.io/immer/pitfalls/#immer-only-supports-unidirectional-trees
  //
  // Unrelated: we use a function here to avoid a deep circular reference (in the children of the
  // copied parent) because react-query will decimate the memory usage otherwise
  if (parent) {
    newSection.parent = () => parent
  }

  newSection.fields =
    schema.fields
      ?.map((fieldSchema) => {
        const field = config.fields?.find((s) => s.key === fieldSchema.name)
        const parent = () => newSection

        // If there is no Field, we'll build a stub
        if (!field) {
          return buildField({
            key: fieldSchema.name,
            schema: fieldSchema,
            value: null,
            version: null,
            parent
          })
        }
        return buildField({ ...field, schema: fieldSchema, parent }, true)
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
              return config.sections.map((x) => mapSection(x, sectionSchema, newSection))
            } else {
              return null
            }
          } else {
            // Build a stub
            return buildSection({ key: sectionSchema.key, schema: sectionSchema, fields: [], sections: [] })
          }
        }

        return mapSection(section, sectionSchema, newSection)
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
  if (field.version === null && field.value === null) {
    return
  }

  return {
    key: field.key,
    value: field.value,
    version: field.version,
    remove: field.remove,
    rename: field.rename
  }
}

function mapDraftSectionToRequestBody(section: DraftSection): Config {
  const body: Config = {
    key: section.key,
    fields: section.fields?.map((f) => mapDraftFieldToRequestBody(f)).filter(filterDefined) ?? [],
    sections: section.sections?.map((s) => mapDraftSectionToRequestBody(s)) ?? []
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

export interface DiffAction {
  path: string[]
  title: string[]
  action: "add" | "remove" | "update" | "rename"
  type?: FieldSchemaType
  description?: string
  exclude?: boolean
  target: DraftNode
}

export function diffNode(target: DraftNode, parent: { key: string; title: string }[] = []): DiffAction[] {
  const { source, schema } = target
  const targetName = target.rename ?? target.key
  const targetTitle = nodeTitle(target)

  const path = [...parent, { key: targetName, title: targetTitle }]

  const schemaType = schemaNodeIsField(schema) ? schema.type : undefined

  // DraftFields that have no value or version are client-side only and can be ignored
  if (isDraftField(target) && target.version === null && target.value === null) {
    return []
  }

  if (!source) {
    if (target.remove) {
      console.warn("Trying to remove a non-existing node")
      return []
    }
    if (isDraftField(target)) {
      return [
        {
          target,
          path: path.map((x) => x.key),
          title: path.map((x) => x.title),
          action: "add",
          type: schemaType,
          description: `Field "${targetName}" will be added and set to ${fieldValueToString(schemaType ?? "string", target.value)}`
        }
      ]
    } else if (isDraftSection(target)) {
      const result: DiffAction[] = [
        {
          target,
          path: path.map((x) => x.key),
          title: path.map((x) => x.title),
          action: "add",
          type: schemaType,
          description: `${schema.name} "${targetName}" will be added`
        }
      ]
      return result
    }
    return []
  }

  // If the types are different, we can't compare them
  if (source.type !== target.type) {
    return []
  }

  // this applies to any config node
  if (target.remove) {
    if (isDraftField(target)) {
      return [
        {
          target,
          path: path.map((x) => x.key),
          title: path.map((x) => x.title),
          action: "remove",
          type: schemaType,
          description: `${target.key} will be cleared`
        }
      ]
    } else if (isDraftSection(target)) {
      return [
        {
          target,
          path: path.map((x) => x.key),
          title: path.map((x) => x.title),
          action: "remove",
          type: schemaType,
          description: `${schema.name} "${targetName}" and its fields will be removed`
        }
      ]
    }
    return []
  }

  const result: DiffAction[] = []

  const sourceName = source.rename ?? source.key
  if (sourceName !== targetName) {
    result.push({
      target,
      path: path.map((x) => x.key),
      title: path.map((x) => x.title),
      action: "rename",
      type: schemaType,
      description: `"${sourceName}" will be renamed to "${targetName}"`
    })
  }

  if (isDraftField(source) && isDraftField(target)) {
    if (source.value !== target.value) {
      result.push({
        target,
        path: path.map((x) => x.key),
        title: path.map((x) => x.title),
        action: "update",
        type: schemaType,
        description: `${source.key} will be updated to ${fieldValueToString(schemaType ?? "string", target.value)}`
      })
    }
  }

  return result
}

export function diffConfig(target: DraftNode, parent: { key: string; title: string }[] = []): DiffAction[] {
  const targetName = target.rename ?? target.key
  const targetTitle = nodeTitle(target)

  const path = [...parent, { key: targetName, title: targetTitle }]

  const result = diffNode(target, parent)
  if (isDraftSection(target)) {
    const diffs: DiffAction[] = []
    for (const item of target.fields ?? []) {
      diffs.push(...diffConfig(item, path))
    }
    for (const item of target.sections ?? []) {
      diffs.push(...diffConfig(item, path))
    }
    // only stub for multiValued sections with child diffs
    // do not stub an action if diff from current section has diffs already
    if (diffs.length && !result.length && target.schema.multiValued) {
      result.push({
        path: path.map((x) => x.key),
        title: path.map((x) => x.title),
        action: "update",
        target,
        description: `Section "${targetName}" contains changes`,
        exclude: true
      })
    }
    result.push(...diffs)
  }

  return result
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
export const findTitle = (node: DraftNode): string => {
  const targetTitle = nodeTitle(node)

  // If there is a parent title, prepend it. However, we stop if there is no
  // grandparent because we don't want to include the root node.
  const parent = node.parent?.()
  const grandparent = parent?.parent?.()
  if (parent && grandparent) {
    const parentTitle = findTitle(parent)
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
