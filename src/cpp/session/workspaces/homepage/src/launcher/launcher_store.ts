import { useContext } from "react"
import { create, useStore } from "zustand"
import { persist } from "zustand/middleware"
import { LauncherStoreContext } from "./launcher_store_provider"
import { JupyterLab, Positron, RStudio, VSCode, type Workbench } from "@/lib/workbenches"
import type { ZodRecentProjectMultiId, ZodSession } from "@/lib/api/schemas"

export interface LauncherOptions {
  project?: Pick<ZodRecentProjectMultiId, "id" | "ids" | "name" | "path" | "workbenches" | "last_editor">
  session?: Pick<ZodSession, "id" | "launch_parameters" | "url" | "workbench">
  workbenches: Workbench[]
  workbench?: Workbench
  lastUsedImages: Record<string, string> // { cluster: image }
}

export type LauncherState = {
  open: boolean
} & LauncherOptions

interface LauncherActions {
  setWorkbenches: (workbenches: Workbench[]) => void
  setWorkbench: (workbench: Workbench | undefined) => void
  setLauncherSession: (session: Pick<ZodSession, "id" | "launch_parameters" | "url" | "workbench"> | undefined) => void
  setLauncherProject: (
    project: Pick<ZodRecentProjectMultiId, "id" | "ids" | "name" | "path" | "workbenches" | "last_editor"> | undefined
  ) => void
  clearLauncherOptions: () => void
  setLauncherOptions: (options: LauncherOptions) => void
  setLauncherOpen: (open: boolean) => void
  setLastUsedImage: (cluster: string, image: string) => void
}

export type LauncherStore = LauncherState & LauncherActions

export const createLauncherStore = () =>
  create<LauncherStore>()(
    persist(
      (set) => ({
        project: undefined,
        session: undefined,
        workbenches: [],
        workbench: undefined,
        open: false,
        lastUsedImages: {},
        setLauncherProject: (project) =>
          set(() => {
            // For RStudio projects specifically, all four workbenches are allowed
            // because JupyterLab, Positron, and VS Code can all open arbitrary folders
            //
            // For any other project, RStudio is restricted because RStudio requires a .Rproj file in
            // order to open correctly
            const workbenches = new Set<Workbench>([JupyterLab, Positron, VSCode, RStudio])
            if (!project?.workbenches.includes(RStudio)) {
              workbenches.delete(RStudio)
            }
            // select a sensible default workbench from the list of available workbenches
            // or fallback to Positron (which is the best one)
            const workbench =
              project?.last_editor && workbenches.has(project.last_editor)
                ? project.last_editor
                : (project?.workbenches.at(0) ?? Positron)
            return { project, session: undefined, workbench, workbenches: Array.from(workbenches) }
          }),
        setLauncherSession: (session) =>
          set(() => {
            // resuming has special behavior for RStudio sessions:
            // restrict workbenches and auto-set to RStudio workbench
            const workbench = session?.workbench === RStudio ? RStudio : undefined
            const workbenches: Workbench[] = session?.workbench === RStudio ? [RStudio] : []
            return { session, project: undefined, workbench, workbenches }
          }),
        setLauncherOptions: (options) => set(() => ({ ...options })),
        clearLauncherOptions: () =>
          set(() => ({ project: undefined, session: undefined, workbench: undefined, workbenches: [] })),
        setWorkbenches: (workbenches) => set(() => ({ workbenches })),
        setWorkbench: (workbench) => set(() => ({ workbench })),
        setLauncherOpen: (open) => set(() => ({ open })),
        setLastUsedImage: (cluster, image) =>
          set((state) => ({
            lastUsedImages: {
              ...state.lastUsedImages,
              [cluster]: image
            }
          }))
      }),
      {
        name: "launcher-store",
        // Limit which properties are persisted
        partialize: (state) => ({ lastUsedImages: state.lastUsedImages })
      }
    )
  )

/**
 * Hook to access the projects table store.
 */
export const useLauncherStore = <T>(selector: (state: LauncherStore) => T) => {
  const store = useContext(LauncherStoreContext)

  if (store === undefined) {
    throw new Error("useLauncherStore must be used within a LauncherStoreProvider")
  }

  return useStore(store, selector)
}
