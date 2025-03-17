import { ApiClient } from "@/lib/api"
import { DataStore } from "@/lib/store"
import {
  DraftConfig,
  DiffAction,
  diffNodes,
  findDraft,
  isDraftField,
  mapDraftConfigToRequestBody,
  findSchemaNode,
  schemaNodeIsField
} from "@/lib/utils"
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
    // Get draft
    const { config } = this.store.getState()

    const body = mapDraftConfigToRequestBody(config, [])
    await this.apiClient.saveConfig(body)

    // On success, assume the Config is valid.
    const latestConfig = mapDraftConfigToRequestBody(config, undefined)
    this.store.getState().setConfig(latestConfig, schema)

    return latestConfig
  }

  async validateValues() {
    // Get draft
    const { config } = this.store.getState()

    // Perform API call
    const body = mapDraftConfigToRequestBody(config, [])
    await this.apiClient.validateConfig(body)
  }

  getChanges() {
    const { config: draft, lastFetchedConfig, schema } = this.store.getState()

    const dirtyKeys = []
    const diffs = new Map<string, { actions: DiffAction[]; source?: DraftConfig; target: DraftConfig }[]>()

    for (const key of dirtyKeys) {
      const schemaNode = findSchemaNode(schema, key)
      const source = findDraft(lastFetchedConfig, key)
      const target = findDraft(draft, key)
      if (target === undefined) {
        continue
      }
      const actions = diffNodes(source, target, schemaNodeIsField(schemaNode) ? schemaNode : undefined)
      if (!actions.length) {
        continue
      }
      for (const action of actions) {
        action.key = key.join(".")
      }
      // group fields by parent
      let targetKey = key.join(".")
      if (isDraftField(target)) {
        targetKey = key.slice(0, -1).join(".")
      }
      const existing = diffs.get(targetKey) ?? []
      existing.push({ actions, source, target })
      diffs.set(targetKey, existing)
    }

    return diffs
  }

  async reloadServer() {
    // TODO: call reload server
    console.log("reload server")
  }
}
