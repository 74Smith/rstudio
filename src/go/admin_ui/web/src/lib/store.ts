import { useStore } from "zustand"
import { createStore } from "zustand/vanilla"
import { Config, ConfigSchema, FieldSchemaValue, Section } from "./api"
import { ConfigNode, findConfig, mapConfig, mapSection } from "./utils"
import { produce } from "immer"

export interface DataStore {
  schema: ConfigSchema
  config: ConfigNode[]
  lastFetchedConfig: Config
  dirtyKeys: string[][]
  setSchema: (schema: ConfigSchema) => void
  setConfig: (config: Config) => void
  setNodes: (config: ConfigNode[]) => void
  insertSection: (path: string[], key: string, value: Section) => void
  updateValue: (key: string[], value: FieldSchemaValue) => void
  clearValue: (key: string[]) => void
  removeSection: (key: string[]) => void
  setDirty: (key: string[], isDirty: boolean) => void
  reset: () => void
}

const DEFAULT_SCHEMA = {
  schema: { key: "initial", name: "Workbench Configuration", sections: [] },
  config: [],
  lastFetchedConfig: {},
  dirtyKeys: []
}

export const store = createStore<DataStore>((set) => ({
  ...DEFAULT_SCHEMA,
  setSchema: (schema: ConfigSchema) => {
    set(() => ({ schema }))
  },
  setConfig: (config: Config) => {
    set(() => ({ config: mapConfig(config), lastFetchedConfig: { ...config } }))
  },
  setNodes: (config: ConfigNode[]) => {
    set(() => ({ config }))
  },
  insertSection: (path: string[], key: string, value: Section) => {
    set((state) => {
      const config = produce(state.config, (draft: ConfigNode[]) => {
        const configs = findConfig(draft, path)
        if (configs.length > 0) {
          // First match
          const node = configs[0]
          // If the value is an array, it's a Section.
          // So we can just push the new one on
          if (Array.isArray(node[1])) {
            node[1].push([key, mapSection(value)])
          }
        }
      })
      return { ...state, config }
    })
  },
  updateValue: (path: string[], value: FieldSchemaValue) => {
    set((state) => {
      // Use immer so we can do deep mutation in-place.
      const config = produce(state.config, (draft: ConfigNode[]) => {
        // Given the path, find the Config tree,
        const configs = findConfig(draft, path)
        // It can return multiple nodes, check that we found one
        if (configs.length > 0) {
          // First match
          const node = configs[0]
          // If the value is an array, it's a section.
          // Otherwise, it's a leaf Field.
          if (!Array.isArray(node[1])) {
            node[1].value = value
          }
        }
      })
      return { ...state, config }
    })
  },
  clearValue(path: string[]) {
    set((state) => {
      // Use immer so we can do deep mutation in-place.
      const config = produce(state.config, (draft: ConfigNode[]) => {
        // Given the path, find the Config tree,
        const configs = findConfig(draft, path)
        // It can return multiple nodes, check that we found one
        if (configs.length > 0) {
          // First match
          const node = configs[0]
          // If the value is an array, it's a section.
          // Otherwise, it's a leaf Field.
          if (!Array.isArray(node[1])) {
            node[1].value = null
          }
        }
      })
      return { ...state, config }
    })
  },
  removeSection(path: string[]) {
    set((state) => {
      const config = produce(state.config, (draft: ConfigNode[]) => {
        // Find the parent
        const parentPath = path.slice(0, path.length - 1)
        const configs = findConfig(draft, parentPath)
        if (configs.length > 0) {
          // First match
          const node = configs[0]
          // If the value is an Array, it's a Section.
          const value = node[1]
          if (Array.isArray(value)) {
            const index = value.findIndex((x) => x[0] === path[path.length - 1])
            if (index !== -1) {
              value.splice(index, 1)
            }
          }
        }
      })
      return { ...state, config }
    })
  },
  setDirty: (key: string[], isDirty: boolean) => {
    set((state) => ({
      dirtyKeys: isDirty ? [key, ...state.dirtyKeys] : state.dirtyKeys.filter((x) => x.join(".") !== key.join("."))
    }))
  },
  reset: () => {
    set(DEFAULT_SCHEMA)
  }
}))

export const useDataStore = () => {
  return useStore(store)
}

/**
 * Returns whether the given key is dirty.
 */
export function useIsDirty(key: string[]) {
  const { dirtyKeys } = useDataStore()
  return dirtyKeys.map((x) => x.join(".")).includes(key.join("."))
}
