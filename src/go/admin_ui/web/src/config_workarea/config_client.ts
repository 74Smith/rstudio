import { ApiClient } from "@/lib/api"
import { mergeValidate } from "@/lib/merge_validate"
import { DataStore } from "@/lib/store"
import { DiffAction, diffConfig, isDraftField, mapDraftConfigToRequestBody } from "@/lib/utils"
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
    const schema = this.store.getState().schema
    this.store.getState().setConfig(body, schema)
    return body
  }

  async fetchStatus() {
    const body = await this.apiClient.fetchStatus()
    this.store.getState().setServerStatus(body)
    return body
  }

  async saveValues() {
    const { config, schema } = this.store.getState()

    const body = mapDraftConfigToRequestBody(config)
    const validated = await this.apiClient.saveConfig(body)

    this.store.getState().setConfig(validated, schema)
    return this.store.getState().config
  }

  async validateValues() {
    const { config } = this.store.getState()

    const body = mapDraftConfigToRequestBody(config)
    const validated = await this.apiClient.validateConfig(body)

    const merged = mergeValidate(validated, config)

    this.store.getState().setDraft(merged)
    return this.store.getState().config
  }

  getChanges() {
    const { config: draft } = this.store.getState()

    const diffs = new Map<string, DiffAction[]>()

    const actions = diffConfig(draft)
    if (!actions.length) {
      return diffs
    }

    for (const action of actions) {
      const { title: path, target } = action
      // group fields by parent
      let targetKey = path.join(" : ")
      if (isDraftField(target)) {
        targetKey = path.slice(0, -1).join(" : ")
      }
      const existing = diffs.get(targetKey) ?? []
      existing.push(action)
      diffs.set(targetKey, existing)
    }

    return diffs
  }

  deployValues() {
    // TODO: Implement deploy
    console.log("Deploying changes")
  }
}
