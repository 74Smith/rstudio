import { produce } from "immer"
import { useStore } from "zustand"
import { createStore } from "zustand/vanilla"
import { Config, ConfigSchema, Section, ServerStatus } from "./api"
import { DraftConfig, DraftSection, findDraft, isDraftSection, mapSection, samePath } from "./utils"

interface DataStoreProperties {
  schema: ConfigSchema
  config: DraftConfig
  serverStatus: ServerStatus
  lastFetchedConfig: DraftConfig
  dirtyKeys: string[][]
}

export interface DataStore extends DataStoreProperties {
  setSchema: (schema: ConfigSchema) => void
  setConfig: (config: Config) => void
  setDraft: (config: DraftConfig) => void
  setServerStatus: (serverStatus: Partial<ServerStatus>) => void
  insertSection: (path: string[], key: string, value: Section) => void
  setDirty: (key: string[], isDirty: boolean) => void
  reset: () => void
}

const DEFAULT_STATE: DataStoreProperties = {
  schema: { key: "initial", name: "Workbench Configuration", sections: [] },
  config: { key: "initial", type: "section", value: [] },
  lastFetchedConfig: { key: "initial", type: "section", value: [] },
  dirtyKeys: [],
  serverStatus: { workbench: "active", launcher: "active" }
}

export const store = createStore<DataStore>((set) => ({
  ...DEFAULT_STATE,
  setSchema: (schema: ConfigSchema) => {
    set(() => ({ schema }))
  },
  setConfig: (config: Config) => {
    set(() => ({ config: mapSection(config)[0], lastFetchedConfig: mapSection(config)[0], dirtyKeys: [] }))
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
          if (isDraftSection(node)) {
            node.value.push(newSection)
          }
        }
      })
      return { ...state, config }
    })
  },
  setDirty: (key: string[], isDirty: boolean) => {
    set((state) => {
      const index = state.dirtyKeys.findIndex((k) => samePath(k, key))
      if (index !== -1) {
        state.dirtyKeys.splice(index, 1)
      }
      return {
        dirtyKeys: isDirty ? [key, ...state.dirtyKeys] : [...state.dirtyKeys]
      }
    })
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
