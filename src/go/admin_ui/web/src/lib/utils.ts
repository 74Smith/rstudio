import { clsx, type ClassValue } from "clsx"
import { twMerge } from "tailwind-merge"
import { Config, Field, FieldSchema, Section, SectionSchema } from "./api"

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

export interface DraftField {
  type: "field"
  key: string
  value: Field | null
}
export interface DraftSection {
  type: "section"
  key: string
  value: (DraftField | DraftSection)[] | null
}
export type DraftConfig = DraftSection[]

/**
 * Maps a `Section` to a `(DraftField | DraftSection)[]`
 *
 * Note that this function does not know the current Section's key, so it can
 * only map its children.
 */
export function mapSection(section: Section): (DraftField | DraftSection)[] {
  return Object.entries(section)
    .map(([key, item]): DraftSection | DraftField | null => {
      if (item === null) {
        return null
      }

      // If field
      if (Object.keys(item).includes("value") && Object.keys(item).includes("version")) {
        return { type: "field", key, value: item as Field }
      }

      // If section
      return { type: "section", key, value: mapSection(item as Section) }
    })
    .filter((x) => x !== null)
}

/**
 * Maps a `Config` value to `DraftConfig`.
 *
 * `DraftConfig` is the data structure we use to manage the draft state of the
 * `Config`. `DraftConfig` mimics the underlying data structure like
 * Map<string, DraftSection>, that is it is an array of tuples [string, Field |
 * DraftConfig].
 *
 * This transformation is necessary for two reasons: 1) it allows for consistent
 * ordering. 2) allows for duplicate keys. This is necessary because some keys
 * are user generated, such as the multiValues sections. When setting the names
 * for those sections, we must allow users to enter a state where there are key
 * collisions, e.g. there may be a group1 and without this feature it would be
 * difficult to type group10.
 *
 * Config types are really just a Record<string, Section> so we just map to
 * mapSection.
 */
export function mapConfig(config: Config): DraftConfig {
  return Object.entries(config).map(([key, section]) => {
    return { type: "section", key, value: mapSection(section) }
  })
}

export function isDraftSection(section?: DraftSection | DraftField | DraftConfig): section is DraftSection {
  if (!section || Array.isArray(section)) {
    return false
  }

  return section.type === "section"
}

export function isDraftField(field?: DraftSection | DraftField | DraftConfig): field is DraftField {
  if (!field || Array.isArray(field)) {
    return false
  }

  return field.type === "field"
}

export function isDraftConfig(config?: DraftSection | DraftField | DraftConfig): config is DraftConfig {
  if (config && Array.isArray(config)) {
    return true
  }

  return false
}

export function findDraftField(data: DraftConfig | DraftField | DraftSection, keys: string[]) {
  const field = findDraft(data, keys)
  if (isDraftField(field)) {
    return field
  }
}

export function findDraftSection(data: DraftConfig | DraftField | DraftSection, keys: string[]) {
  const section = findDraft(data, keys)
  if (isDraftSection(section)) {
    return section
  }
}

/**
 * Find the "slice" of the `DraftConfig` given a path of keys.
 */
export function findDraft(
  config: DraftConfig | DraftField | DraftSection,
  keys: string[]
): DraftConfig | DraftSection | DraftField | undefined {
  if (keys.length === 0) {
    return config
  }

  // Field
  if (isDraftField(config)) {
    if (keys.length === 1 && keys[0] === config.key) {
      return config
    }
  }

  // Section
  if (isDraftSection(config)) {
    return findDraftInSection(config, keys)
  }

  // Config
  if (isDraftConfig(config)) {
    for (const section of config) {
      const { value } = section

      if (!value) {
        continue
      }

      const found = findDraftInSection(section, keys)
      if (found) {
        return found
      }
    }
  }

  return undefined // If no match is found
}

function findDraftInSection(
  section: DraftSection | DraftField,
  keys: string[]
): DraftConfig | DraftSection | DraftField | undefined {
  if (keys.length === 0) {
    console.log("here", section, keys)
    return section
  }

  // Check if the section is a match
  const key = keys[0]
  if (keys.length === 1) {
    return key === section.key ? section : undefined
  }

  // If it's not a Section, it would have matched already.
  if (!isDraftSection(section)) {
    return
  }

  if (section.value) {
    for (const item of section.value) {
      const found = findDraftInSection(item, keys.slice(1))
      if (found) {
        return found
      }
    }
  }

  return
}

export function findSchemaNode(data: SectionSchema, keys: string[]): SectionSchema | FieldSchema | undefined {
  const key = keys[0] // Get the first key in the path

  // Check if the current data matches the first key
  if (data.key === key || data.name === key) {
    if (keys.length === 1) {
      // If this is the last key in the path, return the current data
      return data
    } else {
      if (data.fields) {
        for (const field of data.fields) {
          const result = findSchemaNode(field, keys.slice(1))
          if (result) return result
        }
      }

      // Otherwise, search the sections recursively
      if (data.sections) {
        for (const section of data.sections) {
          const result = findSchemaNode(section, keys.slice(1))
          if (result) return result
        }
      }
    }
  }

  return undefined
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
