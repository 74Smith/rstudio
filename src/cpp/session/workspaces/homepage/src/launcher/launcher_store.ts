import { useContext } from "react"
import { create, useStore } from "zustand"
import { LauncherStoreContext } from "./launcher_store_provider"
import { RStudio, type Workbench } from "@/lib/workbenches"
import type { ZodRecentProject, ZodSession } from "@/lib/api/schemas"

export interface LauncherOptions {
  project?: Pick<ZodRecentProject, "id" | "name" | "path" | "workbenches">
  session?: Pick<ZodSession, "id" | "launch_parameters" | "url" | "workbench">
  workbenches: Workbench[]
  workbench?: Workbench
}

export type LauncherState = {
  open: boolean
} & LauncherOptions

interface LauncherActions {
  setWorkbenches: (workbenches: Workbench[]) => void
  setWorkbench: (workbench: Workbench | undefined) => void
  setLauncherSession: (session: Pick<ZodSession, "id" | "launch_parameters" | "url" | "workbench"> | undefined) => void
  setLauncherProject: (project: Pick<ZodRecentProject, "id" | "name" | "path" | "workbenches"> | undefined) => void
  clearLauncherOptions: () => void
  setLauncherOptions: (options: LauncherOptions) => void
  setLauncherOpen: (open: boolean) => void
}

export type LauncherStore = LauncherState & LauncherActions

export const createLauncherStore = () =>
  create<LauncherStore>()((set) => ({
    project: undefined,
    session: undefined,
    workbenches: [],
    workbench: undefined,
    open: false,
    setLauncherProject: (project) =>
      set(() => ({ project, session: undefined, workbench: undefined, workbenches: [] })),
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
    setLauncherOpen: (open) => set(() => ({ open }))
  }))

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
