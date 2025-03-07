import { ApiClient } from "@/lib/api"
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
    const schema = await this.apiClient.fetchSchema()
    this.store.getState().setSchema(schema)
    return schema
  }

  async fecthValues() {
    const body = await this.apiClient.fetchConfig()
    this.store.getState().setConfig(body)
    return body
  }

  async saveValues() {
    // Get draft
    const { config, dirtyKeys } = this.store.getState()

    // Perform API call
    const body = mapConfigToRequestBody(config, dirtyKeys)
    await this.apiClient.saveConfig(body)

    // On success, assume the Config is valid.
    const latestConfig = mapConfigToRequestBody(config, undefined)
    this.store.getState().setConfig(latestConfig)
    return latestConfig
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
