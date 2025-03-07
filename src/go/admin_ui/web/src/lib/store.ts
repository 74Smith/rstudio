import { useStore } from "zustand"
import { createStore } from "zustand/vanilla"
import { Config, ConfigSchema, FieldSchemaValue, Section, ServerStatus } from "./api"
import { ConfigNode, findConfig, mapConfig, mapSection } from "./utils"
import { produce } from "immer"

interface DataStoreProperties {
  schema: ConfigSchema
  config: ConfigNode[]
  serverStatus: ServerStatus
  lastFetchedConfig: Config
  dirtyKeys: string[][]
}

export interface DataStore extends DataStoreProperties {
  setSchema: (schema: ConfigSchema) => void
  setConfig: (config: Config) => void
  setNodes: (config: ConfigNode[]) => void
  setServerStatus: (serverStatus: Partial<ServerStatus>) => void
  insertSection: (path: string[], key: string, value: Section) => void
  updateValue: (key: string[], value: FieldSchemaValue) => void
  clearValue: (key: string[]) => void
  removeSection: (key: string[]) => void
  setDirty: (key: string[], isDirty: boolean) => void
  reset: () => void
}

const DEFAULT_STATE: DataStoreProperties = {
  schema: { key: "initial", name: "Workbench Configuration", sections: [] },
  config: [],
  lastFetchedConfig: {},
  dirtyKeys: [],
  serverStatus: { workbench: "active", launcher: "active" }
}

export const store = createStore<DataStore>((set) => ({
  ...DEFAULT_STATE,
  setSchema: (schema: ConfigSchema) => {
    set(() => ({ schema }))
  },
  setConfig: (config: Config) => {
    set(() => ({ config: mapConfig(config), lastFetchedConfig: { ...config }, dirtyKeys: [] }))
  },
  setNodes: (config: ConfigNode[]) => {
    set(() => ({ config }))
  },
  insertSection: (path: string[], key: string, value: Section) => {
    set((state) => {
      const config = produce(state.config, (draft: ConfigNode[]) => {
        const configs = findConfig(draft, path)
        if (configs !== undefined) {
          // First match
          const node = configs[1]
          // If the value is an array, it's a Section.
          // So we can just push the new one on
          if (Array.isArray(node)) {
            node.push([key, mapSection(value)])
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
        if (configs !== undefined) {
          // First match
          const node = configs[1]
          // If the value is an array, it's a section.
          // Otherwise, it's a leaf Field.
          if (!Array.isArray(node)) {
            node.value = value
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
        if (configs !== undefined) {
          // First match
          const node = configs[1]
          // If the value is an array, it's a section.
          // Otherwise, it's a leaf Field.
          if (!Array.isArray(node)) {
            node.value = null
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
        if (configs !== undefined) {
          // First match
          const node = configs[1]
          // If the value is an Array, it's a Section.
          if (Array.isArray(node)) {
            const index = node.findIndex((x) => x[0] === path[path.length - 1])
            if (index !== -1) {
              node.splice(index, 1)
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
  setServerStatus: (serverStatus: Partial<ServerStatus>) => {
    set((state) => {
      const newStatus = { ...state.serverStatus, ...serverStatus }
      return { ...state, serverStatus: newStatus }
    })
  },
  reset: () => {
    set(DEFAULT_STATE)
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

  // Use a serialized key because string[] will may not pass equality check
  const serializedKey = key.join(".")
  return dirtyKeys.map((x) => x.join(".")).some((x) => x.startsWith(serializedKey))
}
