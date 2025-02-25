import { clsx, type ClassValue } from "clsx"
import { twMerge } from "tailwind-merge"
import { Config, Field, Section } from "./api"

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

function flattenSection(store: Map<string, Field>, parent: string, section: Section) {
  Object.entries(section).forEach(([k, value]) => {
    const key = [parent, k].join(".")
    if (value === null) {
      store.delete(key)
      return
    }

    if (typeof value === "object") {
      if ("version" in value && "value" in value) {
        store.set(key, value as Field)
      } else {
        flattenSection(store, key, value)
      }
    } else {
      store.set(key, { version: null, value })
    }
  })
}

export function flattenValues(config: Config) {
  const store = new Map<string, Field>()

  Object.entries(config).forEach(([key, section]) => {
    flattenSection(store, key, section)
  })

  return store
}
