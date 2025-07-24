import type { OnChangeFn, RowSelectionState, SortingState, VisibilityState } from "@tanstack/react-table"
import { useContext } from "react"
import { createStore, useStore } from "zustand"
import { persist } from "zustand/middleware"
import { ProjectsTableStoreContext } from "./projects_table_store_provider"

interface ProjectsTableState {
  rowSelection: RowSelectionState
  sorting: SortingState
  columnVisibility: VisibilityState
}

interface ProjectsTableActions {
  setRowSelection: OnChangeFn<RowSelectionState>
  setSorting: OnChangeFn<SortingState>
  setColumnVisibility: OnChangeFn<VisibilityState>
}

export const defaultColumnVisibility = () => ({
  host: false,
  cluster: false,
  jobId: false,
  queue: false,
  image: false,
  awsRole: false,
  databricksInstance: false,
  snowflakeRole: false
})

export type ProjectsTableStore = ProjectsTableState & ProjectsTableActions

/**
 * Zustand store for managing the state of the projects table.
 */
export const createProjectsTableStore = () =>
  createStore<ProjectsTableStore>()(
    persist(
      (set) => ({
        rowSelection: {},
        sorting: [],
        columnVisibility: { ...defaultColumnVisibility() },
        setRowSelection: (updater) =>
          set((state) => ({ rowSelection: updater instanceof Function ? updater(state.rowSelection) : updater })),
        setSorting: (updater) =>
          set((state) => ({ sorting: updater instanceof Function ? updater(state.sorting) : updater })),
        setColumnVisibility: (updater) =>
          set((state) => ({
            columnVisibility: updater instanceof Function ? updater(state.columnVisibility) : updater
          }))
      }),
      {
        name: "projects-table",
        partialize: (state) => ({
          columnVisibility: state.columnVisibility
        }),
        version: 1,
        migrate: (persistedState, version) => {
          if (version === 0) {
            const state = persistedState as Partial<ProjectsTableState>
            const existingColumns = state.columnVisibility
            // disable all new columns by default for returning users
            // who happened to be on the old store
            state.columnVisibility = {
              ...defaultColumnVisibility(),
              ...existingColumns
            }
            return state
          }

          return persistedState
        }
      }
    )
  )

/**
 * Hook to access the projects table store.
 *
 * @example
 * const rowSelection = useProjectsTableStore((state) => state.rowSelection)
 * const setRowSelection = useProjectsTableStore((state) => state.setRowSelection)
 */
export const useProjectsTableStore = <T>(selector: (state: ProjectsTableStore) => T) => {
  const store = useContext(ProjectsTableStoreContext)

  if (store === undefined) {
    throw new Error("useProjectsTableStore must be used within a ProjectsTableStoreProvider")
  }

  return useStore(store, selector)
}
