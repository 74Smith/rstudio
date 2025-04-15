import { ApiClient, BadRequestError, ConflictError, ValidationError } from "@/lib/api"
import { DiffAction, diffConfig } from "@/lib/diff"
import { mergeValidate } from "@/lib/merge_validate"
import { DataStore } from "@/lib/store"
import { DraftNode, DraftSection, isDraftField, mapDraftConfigToRequestBody, traverse } from "@/lib/utils"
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
    if (!body) {
      return
    }
    try {
      const draft = await this.apiClient.saveConfig(body)
      this.store.getState().setConfig(draft, schema)
    } catch (e) {
      if (e instanceof BadRequestError || e instanceof ConflictError) {
        // Handle 400 and 409 errors: they still return a Config object with
        // attached error objects.
        const draft = e.details as DraftSection
        const merged = mergeValidate(draft, config)
        this.store.getState().setDraft(merged)
      } else {
        // Unhandled exception
        throw e
      }
    }
    return this.store.getState().config
  }

  async validateValues() {
    const { config } = this.store.getState()

    const body = mapDraftConfigToRequestBody(config)
    if (!body) {
      return
    }
    const validated = await this.apiClient.validateConfig(body)

    const merged = mergeValidate(validated, config)

    this.store.getState().setDraft(merged)
    return validateChanges(this.store.getState().config)
  }

  async deployValues() {
    return this.apiClient.deployConfig()
  }
}

export function validateChanges(config: DraftSection) {
  const errors = new Map<string, DraftNode & { errors: ValidationError[] }>()

  traverse(config, (node) => {
    // TODO: remove version_mismatch filter
    const errs = node.errors.filter((err) => err.type !== "version_mismatch")
    if (errs.length) {
      errors.set(node.cid, { ...node, errors: errs })
    }
    return false
  })

  // remove any errors that found in the diffs
  // because those will be rendered separately
  const diffs = getChanges(config)
  for (const [, actions] of diffs) {
    for (const action of actions) {
      const { target } = action
      errors.delete(target.cid)
    }
  }

  return { diffs, errors }
}

export function getChanges(draft: DraftNode) {
  const diffs = new Map<string, DiffAction[]>()

  const actions = diffConfig(draft)
  if (!actions.length) {
    return diffs
  }

  for (const action of actions) {
    const { title, target } = action

    // group fields by parent
    // skip root
    let targetKey = title.slice(1).join(" : ")
    if (isDraftField(target)) {
      // skip root
      targetKey = title.slice(1, -1).join(" : ")
    }
    const existing = diffs.get(targetKey) ?? []
    existing.push(action)
    diffs.set(targetKey, existing)
  }

  return diffs
}
