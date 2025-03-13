import { produce } from "immer"
import { useStore } from "zustand"
import { createStore } from "zustand/vanilla"
import { Config, ConfigSchema, FieldSchemaValue, Section, ServerStatus } from "./api"
import {
  DraftConfig,
  DraftSection,
  findDraft,
  findDraftField,
  isDraftConfig,
  isDraftField,
  isDraftSection,
  mapConfig,
  mapSection
} from "./utils"

interface DataStoreProperties {
  schema: ConfigSchema
  config: DraftConfig
  serverStatus: ServerStatus
  lastFetchedConfig: Config
  dirtyKeys: string[][]
}

export interface DataStore extends DataStoreProperties {
  setSchema: (schema: ConfigSchema) => void
  setConfig: (config: Config) => void
  setDraft: (config: DraftConfig) => void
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
  setDraft: (config: DraftConfig) => {
    set(() => ({ config }))
  },
  insertSection: (path: string[], key: string, value: Section) => {
    set((state) => {
      const config = produce(state.config, (draft: DraftConfig) => {
        const node = findDraft(draft, path)
        if (node) {
          const newSection: DraftSection = { type: "section", key, value: mapSection(value) }
          if (isDraftConfig(node)) {
            node.push(newSection)
          } else if (isDraftSection(node)) {
            if (node.value) {
              node.value.push(newSection)
            } else {
              node.value = [newSection]
            }
          }
        }
      })
      return { ...state, config }
    })
  },
  updateValue: (path: string[], value: FieldSchemaValue) => {
    set((state) => {
      // Use immer so we can do deep mutation in-place.
      const config = produce(state.config, (draft: DraftConfig) => {
        // Given the path, find the Config tree,
        const field = findDraftField(draft, path)
        if (field) {
          if (field.value) {
            field.value.value = value
          } else {
            field.value = { value, version: null }
          }
        }
      })
      return { ...state, config }
    })
  },
  clearValue(path: string[]) {
    set((state) => {
      // Use immer so we can do deep mutation in-place.
      const config = produce(state.config, (draft: DraftConfig) => {
        // Given the path, find the Config tree,
        const node = findDraft(draft, path)
        // It can return multiple nodes, check that we found one
        if (node) {
          if (isDraftField(node) || isDraftSection(node)) {
            node.value = null
          }
        }
      })
      return { ...state, config }
    })
  },
  removeSection(path: string[]) {
    set((state) => {
      const config = produce(state.config, (draft: DraftConfig) => {
        // Find the parent
        const parentPath = path.slice(0, path.length - 1)
        const parent = findDraft(draft, parentPath)
        if (parent) {
          if (isDraftSection(parent) && parent.value) {
            const index = parent.value.findIndex((x) => x.key === path[path.length - 1])
            if (index !== -1) {
              parent.value.splice(index, 1)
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
