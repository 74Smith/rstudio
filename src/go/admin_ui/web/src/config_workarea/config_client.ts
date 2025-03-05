import { ApiClient } from "@/lib/api"
import { MOCK_SCHEMA, MOCK_VALUES } from "@/lib/mocks"
import { DataStore } from "@/lib/store"
import { mapConfig, mapConfigToRequestBody } from "@/lib/utils"
import { atomizeChangeset, diff } from "json-diff-ts"
import { StoreApi } from "zustand"

export class ConfigClient {
  apiClient: ApiClient
  store: StoreApi<DataStore>

  constructor(apiClient: ApiClient, store: StoreApi<DataStore>) {
    this.apiClient = apiClient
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

  async saveValues() {
    // Get draft
    const { config, dirtyKeys } = this.store.getState()

    // Perform API call
    const body = mapConfigToRequestBody(config, dirtyKeys)
    const response = await this.apiClient.saveConfig(body)

    // Update state
    this.store.getState().setConfig(response)

    return response
  }

  async validateValues() {
    // Get draft
    const { config, dirtyKeys } = this.store.getState()

    // Perform API call
    const body = mapConfigToRequestBody(config, dirtyKeys)
    await this.apiClient.validateConfig(body)
  }

  getChanges() {
    const { config, lastFetchedConfig } = this.store.getState()
    return atomizeChangeset(diff(config, mapConfig(lastFetchedConfig), {}))
  }
}
