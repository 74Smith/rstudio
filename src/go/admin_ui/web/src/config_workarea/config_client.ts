import { Evt } from "@/lib/evt"
import { MOCK_SCHEMA } from "@/lib/mocks"
import { DataStore } from "@/lib/store"
import { atomizeChangeset, diff } from "json-diff-ts"
import { StoreApi } from "zustand"

interface ConfigClientEvents {
  error: (error: Error) => void
  init: () => void
}

export class ConfigClient extends Evt<ConfigClientEvents> {
  store: StoreApi<DataStore>

  constructor(store: StoreApi<DataStore>) {
    super()
    this.store = store
  }

  async init() {
    // TODO: fetch schema and values
    this.fire("init")
  }

  async fetchSchema() {
    // TODO: replace mock by fetching values from the API
    this.store.getState().setSchema(MOCK_SCHEMA)
    return MOCK_SCHEMA
  }

  async fecthValues() {
    // TODO perform fetch
  }

  changes() {
    const { values, draftValues } = this.store.getState()

    return atomizeChangeset(diff(values, draftValues, {}))
  }
}
