import { persist } from "zustand/middleware"
import { create } from "zustand"

export interface CollapsibleState {
  ids: string[]
}

export interface CollapsibleActions {
  setCollapsed: (id: string, value: boolean) => void
}

export type CollapsibleStore = CollapsibleState & CollapsibleActions

/**
 * Zustand store for managing collapsible sections keyed by `id`
 */
export const useCollapsibleStore = create<CollapsibleStore>()(
  persist(
    (set) => ({
      ids: [],
      setCollapsed: (id, value) =>
        set((state) => {
          const ids = new Set(state.ids)
          if (value) {
            ids.add(id)
          } else {
            ids.delete(id)
          }

          return { ids: Array.from(ids) }
        })
    }),
    {
      name: "collapsible-state"
    }
  )
)
