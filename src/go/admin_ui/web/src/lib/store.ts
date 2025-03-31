import { produce } from "immer"
import { useMemo } from "react"
import { useStore } from "zustand"
import { createStore } from "zustand/vanilla"
import { Config, SectionSchema, ServerStatus, sortErrors } from "./api"
import { DraftConfig, DraftNode, filterDefined, findDraft, mapSection, traverse } from "./utils"

interface DataStoreProperties {
  schema: SectionSchema
  config: DraftConfig
  serverStatus: ServerStatus
  lastFetchedConfig: DraftConfig
}

export interface DataStore extends DataStoreProperties {
  setSchema: (schema: SectionSchema) => void
  setConfig: (config: Config, schema: SectionSchema) => void
  setDraft: (config: DraftConfig) => void
  setServerStatus: (serverStatus: Partial<ServerStatus>) => void
  setDirty: (node: string[], dirty?: boolean) => void
  reset: () => void
}

const initialConfig = (): DraftConfig => {
  return {
    cid: "initial",
    type: "section",
    key: "initial",
    schema: { key: "initial", name: "Workbench Configuration", sections: [] },
    sections: [],
    fields: []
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
  setSchema: (schema: SectionSchema) => {
    set(() => ({ schema }))
  },
  setConfig: (config: Config, schema: SectionSchema) => {
    const value = mapSection(config, schema)
    set({ config: value, lastFetchedConfig: value })
  },
  setDraft: (config: DraftConfig) => {
    set({ config })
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

export function findErrorNodes(nodes: DraftNode): DraftNode[] {
  return traverse(nodes, (node) => {
    return (node.errors?.length ?? 0) > 0
  })
}

export function useErrorNodes() {
  const { config } = useDataStore()
  const errorNodes = useMemo(() => {
    return findErrorNodes(config)
  }, [config])
  return errorNodes
}

export function useAnyErrorNodes() {
  const errorNodes = useErrorNodes()
  return errorNodes.length > 0
}

export function useAnyVersionMismatchError() {
  const errors = useErrorNodes()
  return errors.some((node) => node.errors?.some((error) => error.type === "version_mismatch"))
}

export function useHighestErrorLevel() {
  const errorNodes = useErrorNodes()
  const allErrors = errorNodes
    .map((node) => {
      return node.errors
    })
    .filter(filterDefined)
    .flat()
  const sorted = sortErrors(allErrors)
  return sorted[0]?.level
}
