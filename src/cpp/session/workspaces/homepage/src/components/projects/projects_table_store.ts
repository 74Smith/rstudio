import type { OnChangeFn, RowSelectionState, SortingState, VisibilityState } from "@tanstack/react-table"
import { useContext } from "react"
import { createStore, useStore } from "zustand"
import { ProjectsTableStoreContext } from "./projects_table_store_provider"
import { persist } from "zustand/middleware"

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
        columnVisibility: {},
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
        })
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
