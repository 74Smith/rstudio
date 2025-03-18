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
  source?: DraftNode
  schema: FieldSchema | SectionSchema
  value: FieldSchemaValue | DraftNode[]
  errors?: ValidationError[]
}

export type DraftField = Omit<DraftNode, "type" | "value" | "version"> & {
  type: "field"
  schema: FieldSchema
  value: FieldSchemaValue
  version: Field["version"]
}
export type DraftSection = Omit<DraftNode, "type" | "value"> & {
  type: "section"
  schema: SectionSchema
  value: DraftNode[]
}
export type DraftConfig = DraftNode

function filterNull<T>(x: T | null): x is T {
  return x !== null
}

export function buildField(value: Omit<DraftField, "cid" | "type">): DraftField {
  return {
    ...value,
    cid: uuidv4(),
    type: "field"
  }
}

export function buildSection(value: Omit<DraftSection, "cid" | "type">): DraftSection {
  return {
    ...value,
    cid: uuidv4(),
    type: "section"
  }
}

/**
 * Maps a `Section` to a `(DraftField | DraftSection)[]`
 *
 * Note that this function does not know the current Section's key, so it can
 * only map its children.
 */
export function mapSection(section: Section, schema: SectionSchema, key?: string): DraftSection {
  return buildSection({
    key: key ?? schema.key,
    schema,
    value: Object.entries(section[schema.key] ?? section)
      .map(([key, item]): DraftNode | null => {
        if (item === null) {
          return null
        }

        // If field
        if (Object.hasOwn(item, "value") && Object.hasOwn(item, "version")) {
          const field = item as Field
          const fieldSchema = schema.fields?.find((s) => s.name === key)
          if (!fieldSchema) {
            // return null
            throw new Error(`FieldSchema not found: ${key}`)
          }
          return buildField({ key, ...field, schema: fieldSchema })
        }

        // If section
        let sectionSchema = schema.sections?.find((s) => s.key === key)

        if (!sectionSchema) {
          sectionSchema = schema.sections?.find((s) => s.multiValued)
        }

        if (!sectionSchema) {
          // return null
          throw new Error(`SectionSchema not found: ${key}`)
        }

        return mapSection(item as Section, sectionSchema, key)
      })
      .filter(filterNull)
  })
}

export function buildDraft(draft: DraftNode): DraftNode {
  return {
    ...draft,
    value: isDraftSection(draft) ? draft.value.map(buildDraft) : draft.value,
    source: draft
  }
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
  if (keys.length === 1 && keys[0] === config.key) {
    return config
  }

  if (keys[0] !== config.key) {
    return
  }

  // Section
  if (isDraftSection(config)) {
    for (const item of config.value) {
      const found = findDraft(item, keys.slice(1))
      if (found) {
        return found
      }
    }
  }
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
export function mapDraftConfigToRequestBody(
  config: (DraftSection | DraftField)[],
  dirtyKeys?: string[][],
  parent: string[] = []
): Config {
  const result: Record<string, Section | Field | null> = {}

  config.forEach((section) => {
    const { key } = section
    const serializedKey = parent.concat(key).join(".")

    if (isDraftField(section)) {
      const value = section.value
      if (!dirtyKeys || dirtyKeys.map((x) => x.join(".")).includes(serializedKey)) {
        // Skip `null` values if the version is also `null`. These are Fields
        // that the UI have initially set, thus clearing them makes no sense.
        if (value && value.version === null && value.value === null) {
          return
        }
        result[key] = value
      }
    } else if (isDraftSection(section)) {
      const value = section.value

      // Handle nulls
      if (value === null) {
        result[key] = null
        return
      }

      // Dirty sections (newly added or renamed sections) are passed in as-is
      if (!dirtyKeys || dirtyKeys.map((x) => x.join(".")).includes(serializedKey)) {
        // Note that the dirtyKeys parameter is undefined
        result[key] = mapDraftConfigToRequestBody(value, undefined, parent.concat(key))
        return
      }

      // If it's a section, continue to recursively map
      const mappedValue = mapDraftConfigToRequestBody(value, dirtyKeys, parent.concat(key))

      // Only include it in the result if it isn't empty
      if (Object.keys(mappedValue).length !== 0) {
        result[key] = { ...mappedValue }
        return
      }
    }
  })

  return result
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
  action: "add" | "remove" | "update" | "rename"
  type?: FieldSchemaType
  description?: string
  target: DraftNode
}

export function diffConfig(target: DraftNode, parent: string[] = []): DiffAction[] {
  const { source, schema } = target
  const targetName = target.rename ?? target.key
  const path = [...parent, targetName]
  const schemaType = schemaNodeIsField(schema) ? schema.type : undefined
  if (!source) {
    if (target.remove) {
      console.warn("Trying to remove a non-existing node")
      return []
    }
    if (isDraftField(target)) {
      return [
        {
          target,
          path,
          action: "add",
          type: schemaType,
          description: `${targetName} will be added and set to ${fieldValueToString(schemaType ?? "string", target.value)}`
        }
      ]
    } else if (isDraftSection(target)) {
      const result: DiffAction[] = [
        {
          target,
          path,
          action: "add",
          type: schemaType,
          description: `${targetName} will be added`
        }
      ]
      if (isDraftSection(target)) {
        for (const item of target.value) {
          result.push(...diffConfig(item, path))
        }
      }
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
    return [
      {
        target,
        path,
        action: "remove",
        type: schemaType,
        description: `${target.key} will be cleared`
      }
    ]
  }

  const result: DiffAction[] = []

  const sourceName = source.rename ?? source.key
  if (sourceName !== targetName) {
    result.push({
      target,
      path,
      action: "rename",
      type: schemaType,
      description: `"${sourceName}" will be renamed to "${targetName}"`
    })
  }

  if (isDraftField(source) && isDraftField(target)) {
    if (source.value !== target.value) {
      result.push({
        target,
        path,
        action: "update",
        type: schemaType,
        description: `${source.key} will be updated to ${fieldValueToString(schemaType ?? "string", target.value)}`
      })
    }
  }

  if (isDraftSection(target)) {
    for (const item of target.value) {
      result.push(...diffConfig(item, path))
    }
  }

  return result
}

export function traverse(config: DraftNode, predicate: (node: DraftNode) => boolean): DraftNode[] {
  const results: DraftNode[] = []

  if (predicate(config)) {
    results.push(config)
  }

  if (isDraftSection(config)) {
    config.value.forEach((section) => {
      const r = traverse(section, predicate)
      results.push(...r)
    })
  }

  return results
}
