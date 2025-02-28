import { clsx, type ClassValue } from "clsx"
import { twMerge } from "tailwind-merge"
import { Config, Field, FieldSchema, Section, SectionSchema } from "./api"

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

export type ConfigNode = [string, Field | ConfigNode[]]

export function mapSection(section: Section): ConfigNode[] {
  return Object.entries(section)
    .map(([key, bar]): ConfigNode | null => {
      if (bar === null) {
        return null
      }

      // If field
      if (Object.keys(bar).includes("value") && Object.keys(bar).includes("version")) {
        return [key, bar as Field]
      }

      // If section
      return [key, mapSection(bar as Section)]
    })
    .filter((x) => x !== null)
}

export function mapConfig(config: Config): ConfigNode[] {
  return Object.entries(config).map(([key, section]) => {
    return [key, mapSection(section)]
  })
}

export function findConfig(data: ConfigNode[], keys: string[]): ConfigNode[] {
  const key = keys[0] // Get the first key in the path

  // Iterate through the data looking for a matching key
  for (const item of data) {
    if (Array.isArray(item)) {
      const currentKey = item[0] // The key at the current level

      // If the current key matches the first key in the path, proceed further
      if (currentKey === key) {
        if (keys.length === 1) {
          // If we have reached the last key in the path, return the value
          return [item]
        } else {
          // If there are more keys, recursively search in the nested structure
          return findConfig(item[1] as ConfigNode[], keys.slice(1))
        }
      }
    }
  }

  return [] // If no match is found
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
