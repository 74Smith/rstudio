import type { ZodRecentProject, ZodSession } from "@/components/projects/utils"
import type { Workbench } from "@/lib/workbenches"
import { useContext } from "react"
import { create, useStore } from "zustand"
import { LauncherStoreContext } from "./launcher_store_provider"

export interface LauncherOptions {
  project?: Pick<ZodRecentProject, "id" | "name" | "path">
  session?: Pick<ZodSession, "id" | "launch_parameters" | "url">
  workbenches: Workbench[]
  workbench?: Workbench
}

export type LauncherState = {
  open: boolean
} & LauncherOptions

interface LauncherActions {
  setWorkbenches: (workbenches: Workbench[]) => void
  setWorkbench: (workbench: Workbench | undefined) => void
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
    setLauncherOptions: (options) => set(() => ({ ...options })),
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
