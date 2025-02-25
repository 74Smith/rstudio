import { useStore } from "zustand"
import { createStore } from "zustand/vanilla"
import { ConfigSchema, Field, FieldSchemaValue } from "./api"

export interface DataStore {
  schema: ConfigSchema
  dirtyKeys: string[]
  values: Record<string, Field | undefined>
  draftValues: Record<string, Field | undefined>
  setSchema: (schema: ConfigSchema) => void
  insertValue: (key: string, value: string) => void
  updateValue: (key: string, value: string) => void
  clearValue: (key: string) => void
  setDirty: (key: string, isDirty: boolean) => void
  reset: () => void
}

const DEFAULT_SCHEMA = {
  schema: { key: "initial", name: "Workbench Configuration", sections: [] },
  values: {},
  draftValues: {},
  dirtyKeys: []
}

export const store = createStore<DataStore>((set) => ({
  ...DEFAULT_SCHEMA,
  setSchema: (schema: ConfigSchema) => {
    set(() => ({ schema }))
  },
  setValues: (values: Record<string, Field>) => {
    set(() => ({ values }))
  },
  insertValue: (key: string, value: FieldSchemaValue) => {
    set((state) => {
      const newDraft = { ...state.draftValues, ...{ [key]: { version: null, value } } }
      return { ...state, draftValues: newDraft }
    })
  },
  updateValue: (key: string, value: string) => {
    set((state) => {
      const newValue = { version: null, ...state.draftValues[key], value }
      const newDraft = { ...state.draftValues, ...{ [key]: newValue } }

      return { ...state, draftValues: newDraft }
    })
  },
  clearValue(key) {
    set((state) => {
      const newDraftValues = { ...state.draftValues }

      // If the key does not exist in the draft values, we can return early
      if (!newDraftValues[key]) {
        return state
      }

      /**
       * There are two scenarios to handle:
       * 1. If the client previously added the value (version is null), we can
       *    delete the key entirely.
       * 2. If the client did not previously add the value (version is defined),
       *    we set the value to null to clear it out.
       */
      if (newDraftValues[key].version === null) {
        // If the version is not defined, the client added it, so it can be deletedx
        delete newDraftValues[key]
      } else {
        // If the version is defined, the client removed it, so its value should be set to null
        newDraftValues[key].value = null
      }

      return { ...state, draftValues: newDraftValues }
    })
  },
  setDraftValues: (draftValues: Record<string, Field>) => {
    set(() => ({ draftValues }))
  },
  setDirty: (key: string, isDirty: boolean) => {
    set((state) => ({ dirtyKeys: isDirty ? [key, ...state.dirtyKeys] : state.dirtyKeys.filter((x) => x !== key) }))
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
export function useIsDirty(key: string) {
  const { dirtyKeys } = useDataStore()
  return dirtyKeys.includes(key)
}
