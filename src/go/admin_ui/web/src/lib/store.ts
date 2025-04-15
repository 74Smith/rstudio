import { produce } from "immer"
import { useMemo } from "react"
import { useStore } from "zustand"
import { createStore } from "zustand/vanilla"
import { Config, SectionSchema, ServerStatus, sortErrors } from "./api"
import {
  DraftConfig,
  DraftNode,
  DraftSection,
  filterDefined,
  findDraft,
  isDraftSection,
  mapSection,
  traverse
} from "./utils"

interface DataStoreProperties {
  schema: SectionSchema
  config: DraftConfig
  serverStatus: ServerStatus
}

export interface DataStore extends DataStoreProperties {
  setSchema: (schema: SectionSchema) => void
  setConfig: (config: Config, schema: SectionSchema) => void
  setDraft: (config: DraftConfig) => void
  setServerStatus: (serverStatus: Partial<ServerStatus>) => void
  setDirty: (node: string[], dirty?: boolean) => void
  getParent: (node: DraftNode) => DraftSection | undefined
  reset: () => void
}

const initialConfig = (): DraftConfig => {
  return {
    cid: "initial",
    type: "section",
    key: "initial",
    schema: { key: "initial", name: "Workbench Configuration", sections: [] },
    sections: [],
    fields: [],
    errors: []
  }
}

const DEFAULT_STATE: DataStoreProperties = {
  schema: { key: "initial", name: "Workbench Configuration", sections: [] },
  config: initialConfig(),
  serverStatus: { workbench: "active", launcher: "active" }
}

export const store = createStore<DataStore>((set, get) => ({
  ...DEFAULT_STATE,
  setSchema: (schema: SectionSchema) => {
    set(() => ({ schema }))
  },
  setConfig: (config: Config, schema: SectionSchema) => {
    const value = mapSection(config, schema)
    set({ config: value })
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
  getParent: (node: DraftNode) => {
    const config = get().config
    const parents = traverse(config, (n) => {
      if (isDraftSection(n)) {
        if (n.sections?.some((x) => x.cid === node.cid)) {
          return true
        }
        if (n.fields?.some((x) => x.cid === node.cid)) {
          return true
        }
      }

      return false
    })

    // Only DraftSections can be parents.
    return parents[0] as DraftSection | undefined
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
  const dirty = findDirtyNodes(node[0])

  return dirty.length > 0
}

export function findErrorNodes(nodes: DraftNode): DraftNode[] {
  return traverse(nodes, (node) => {
    return node.errors.length > 0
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
  return errors.some((node) => node.errors.some((error) => error.type === "version_mismatch"))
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
