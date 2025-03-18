import { produce } from "immer"
import { useStore } from "zustand"
import { createStore } from "zustand/vanilla"
import { Config, ConfigSchema, Section, SectionSchema, ServerStatus } from "./api"
import {
  DraftConfig,
  DraftNode,
  DraftSection,
  buildDraft,
  findDraft,
  isDraftSection,
  mapSection,
  traverse
} from "./utils"
import { useMemo } from "react"

interface DataStoreProperties {
  schema: ConfigSchema
  config: DraftConfig
  serverStatus: ServerStatus
  lastFetchedConfig: DraftConfig
}

export interface DataStore extends DataStoreProperties {
  setSchema: (schema: ConfigSchema) => void
  setConfig: (config: Config, schema: SectionSchema) => void
  setDraft: (config: DraftConfig) => void
  setServerStatus: (serverStatus: Partial<ServerStatus>) => void
  setDirty: (node: string[], dirty?: boolean) => void
  insertSection: (path: string[], key: string, value: Section) => void
  reset: () => void
}

const initialConfig = (): DraftConfig => {
  return {
    cid: "initial",
    type: "section",
    key: "initial",
    schema: { key: "initial", name: "Workbench Configuration", sections: [] },
    value: []
  }
}

const DEFAULT_STATE: DataStoreProperties = {
  schema: { key: "initial", name: "Workbench Configuration", sections: [] },
  config: initialConfig(),
  lastFetchedConfig: initialConfig(),
  serverStatus: { workbench: "active", launcher: "active" }
}

export const store = createStore<DataStore>((set) => ({
  ...DEFAULT_STATE,
  setSchema: (schema: ConfigSchema) => {
    set(() => ({ schema }))
  },
  setConfig: (config: Config, schema: SectionSchema) => {
    set(() => {
      const lastFetchedConfig = mapSection(config, schema)
      return { config: buildDraft(lastFetchedConfig), lastFetchedConfig }
    })
  },
  setDraft: (config: DraftConfig) => {
    set(() => ({ config }))
  },
  setDirty: (path: string[], dirty = true) => {
    set((state) => {
      const config = produce(state.config, (draft: DraftConfig) => {
        const node = findDraft(draft, path)
        if (node) {
          node.dirty = dirty
        }
      })

      return { ...state, config }
    })
  },
  insertSection: (path: string[], key: string, value: Section) => {
    set((state) => {
      const config = produce(state.config, (draft: DraftConfig) => {
        const node = findDraft(draft, path)
        if (node) {
          const newSection: DraftSection = { type: "section", key, value: mapSection(value) }
          if (isDraftSection(node)) {
            node.value.push(newSection)
          }
        }
      })
      return { ...state, config }
    })
  },
  setServerStatus: (serverStatus: Partial<ServerStatus>) => {
    set((state) => {
      const newStatus = { ...state.serverStatus, ...serverStatus }
      return { ...state, serverStatus: newStatus }
    })
  },
  reset: () => {
    set(DEFAULT_STATE)
  }
}))

export const useDataStore = () => {
  return useStore(store)
}

export function findDirtyNodes(nodes: DraftNode): DraftNode[] {
  return traverse(nodes, (node) => {
    return Boolean(node.dirty)
  })
}

function useDirtyNodes() {
  const { config } = useDataStore()
  const dirtyNodes = useMemo(() => {
    return findDirtyNodes(config)
  }, [config])
  return dirtyNodes
}

export function useAnyDirtyNodes() {
  const dirtyNodes = useDirtyNodes()
  return dirtyNodes.length > 0
}

/**
 * Returns whether the given key is dirty.
 */
export function useIsDirty(node: DraftNode) {
  const dirtyNodes = useDirtyNodes()
  return dirtyNodes.some((n) => n.cid === node.cid)
}

export function useIsSectionDirty(section: SectionSchema): boolean {
  const { config } = useDataStore()

  // Find node with matching schema
  const node = traverse(config, (node: DraftNode) => {
    return node.schema === section
  })

  if (node.length === 0) {
    return false
  }

  // Find any dirty nodes beneath it.
  const dirty = traverse(node[0], (node: DraftNode) => {
    return node.dirty === true
  })

  return dirty.length > 0
}
