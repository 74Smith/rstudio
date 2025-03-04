import { MOCK_SCHEMA, MOCK_VALUES } from "@/lib/mocks"
import { DataStore } from "@/lib/store"
import { mapConfig } from "@/lib/utils"
import { atomizeChangeset, diff } from "json-diff-ts"
import { StoreApi } from "zustand"

export class ConfigClient {
  store: StoreApi<DataStore>

  constructor(store: StoreApi<DataStore>) {
    this.store = store
  }

  async fetchSchema() {
    // TODO: replace mock by fetching values from the API
    this.store.getState().setSchema(MOCK_SCHEMA)
    return MOCK_SCHEMA
  }

  async fecthValues() {
    // TODO perform fetch
    this.store.getState().setConfig(MOCK_VALUES)
    return MOCK_VALUES
  }

  getChanges() {
    const { config, lastFetchedConfig } = this.store.getState()
    return atomizeChangeset(diff(config, mapConfig(lastFetchedConfig), {}))
  }
}
