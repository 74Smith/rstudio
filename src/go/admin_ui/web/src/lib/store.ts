import { useStore } from "zustand"
import { createStore } from "zustand/vanilla"
import { ConfigSchema } from "./api"

export interface DataStore {
  schema: ConfigSchema
  dirtyKeys: string[]
  setSchema: (schema: ConfigSchema) => void
  setDirty: (key: string, isDirty: boolean) => void
  reset: () => void
}

export const store = createStore<DataStore>((set) => ({
  schema: { key: "initial", name: "Workbench Configuration", sections: [] },
  dirtyKeys: [],
  setSchema: (schema: ConfigSchema) => {
    set(() => ({ schema }))
  },
  setDirty: (key: string, isDirty: boolean) => {
    set((state) => ({ dirtyKeys: isDirty ? [key, ...state.dirtyKeys] : state.dirtyKeys.filter((x) => x !== key) }))
  },
  reset: () => {
    set({ schema: undefined, dirtyKeys: [] })
  }
}))

export const useDataStore = () => {
  return useStore(store)
}

/**
 * Returns whether the given key is dirty.
 */
export function useIsDirty(key: string) {
  const { dirtyKeys } = useDataStore()
  return dirtyKeys.includes(key)
}
