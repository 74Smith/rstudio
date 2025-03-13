import { ApiClient } from "@/lib/api"
import { DataStore } from "@/lib/store"
import { mapConfig, mapDraftConfigToRequestBody } from "@/lib/utils"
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

  async fetchValues() {
    const body = await this.apiClient.fetchConfig()
    this.store.getState().setConfig(body)
    return body
  }

  async fetchStatus() {
    const body = await this.apiClient.fetchStatus()
    this.store.getState().setServerStatus(body)
    return body
  }

  async saveValues() {
    // Get draft
    const { config, dirtyKeys } = this.store.getState()

    // Perform API call
    const body = mapDraftConfigToRequestBody(config, dirtyKeys)
    await this.apiClient.saveConfig(body)

    // On success, assume the Config is valid.
    const latestConfig = mapDraftConfigToRequestBody(config, undefined)
    this.store.getState().setConfig(latestConfig)

    return latestConfig
  }

  async validateValues() {
    // Get draft
    const { config, dirtyKeys } = this.store.getState()

    // Perform API call
    const body = mapDraftConfigToRequestBody(config, dirtyKeys)
    await this.apiClient.validateConfig(body)
  }

  getChanges() {
    const { config, lastFetchedConfig } = this.store.getState()
    return atomizeChangeset(diff(config, mapConfig(lastFetchedConfig), {}))
  }

  async previewChanges() {
    // TODO: get changes and set UI to preview mode
    console.log(this.getChanges())
  }

  async reloadServer() {
    // TODO: call reload server
    console.log("reload server")
  }
}
