import { useContext } from "react"
import { create, useStore } from "zustand"
import { persist } from "zustand/middleware"
import { LauncherStoreContext } from "./launcher_store_provider"
import { RStudio, type Workbench } from "@/lib/workbenches"
import type { ZodRecentProject, ZodSession } from "@/lib/api/schemas"

export interface LauncherOptions {
  project?: Pick<ZodRecentProject, "id" | "name" | "path" | "workbenches">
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
  setLauncherProject: (project: Pick<ZodRecentProject, "id" | "name" | "path" | "workbenches"> | undefined) => void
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
