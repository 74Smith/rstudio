import { useContext } from "react"
import { create, useStore } from "zustand"
import { createJSONStorage, persist } from "zustand/middleware"
import z from "zod"
import { LauncherStoreContext } from "./launcher_store_provider"
import { Positron, RStudio, VSCode, Workbenches, type Workbench } from "@/lib/workbenches"
import type { ZodRecentProjectMultiId, ZodSession } from "@/lib/api/schemas"

export interface LauncherOptions {
  project?: Pick<ZodRecentProjectMultiId, "id" | "ids" | "name" | "path" | "workbenches" | "last_editor">
  session?: Pick<ZodSession, "id" | "launch_parameters" | "url" | "workbench">
  availableWorkbenches: Set<Workbench>
  workbenches: Workbench[]
  workbench?: Workbench
  lastUsedImages: Record<string, string> // { cluster: image }
  lastUsedWorkbenches: Map<Workbench, number>
}

export type LauncherState = {
  open: boolean
} & LauncherOptions

interface LauncherActions {
  setWorkbenches: (workbenches: Workbench[]) => void
  setWorkbench: (workbench: Workbench | undefined) => void
  setAvailableWorkbenches: (workbenches: Set<Workbench>) => void
  setLauncherSession: (session: Pick<ZodSession, "id" | "launch_parameters" | "url" | "workbench"> | undefined) => void
  setLauncherProject: (
    project: Pick<ZodRecentProjectMultiId, "id" | "ids" | "name" | "path" | "workbenches" | "last_editor"> | undefined
  ) => void
  clearLauncherOptions: () => void
  setLauncherOptions: (options: LauncherOptions) => void
  setLauncherOpen: (open: boolean) => void
  setLastUsedImage: (cluster: string, image: string) => void
  setLastUsedWorkbench: (workbench: Workbench, ts: number) => void
}

export type LauncherStore = LauncherState & LauncherActions

export const createLauncherStore = () =>
  create<LauncherStore>()(
    persist(
      (set) => ({
        project: undefined,
        session: undefined,
        availableWorkbenches: new Set<Workbench>(),
        workbenches: [],
        workbench: undefined,
        open: false,
        lastUsedImages: {},
        lastUsedWorkbenches: new Map(),
        setLauncherProject: (project) =>
          set((state) => {
            // For RStudio projects specifically, all four workbenches are allowed
            // because JupyterLab, Positron, and VS Code can all open arbitrary folders
            //
            // For any other project, RStudio is restricted because RStudio requires a .Rproj file in
            // order to open correctly
            const workbenches = state.availableWorkbenches.intersection(new Set<Workbench>([Positron, VSCode, RStudio]))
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
          set((state) => {
            // resuming has special behavior for RStudio sessions:
            // restrict workbenches and auto-set to RStudio workbench
            const workbench = session?.workbench
            const workbenches = state.availableWorkbenches.intersection(
              new Set<Workbench>(session?.workbench === RStudio ? [RStudio] : [])
            )
            return {
              session,
              project: undefined,
              workbench,
              workbenches: Array.from(workbenches)
            }
          }),
        setLauncherOptions: (options) => set(() => ({ ...options })),
        clearLauncherOptions: () =>
          set((state) => ({
            project: undefined,
            session: undefined,
            workbench: undefined,
            workbenches: Array.from(state.availableWorkbenches)
          })),
        setAvailableWorkbenches: (availableWorkbenches) => set(() => ({ availableWorkbenches })),
        setWorkbenches: (workbenches) => set(() => ({ workbenches })),
        setWorkbench: (workbench) => set(() => ({ workbench })),
        setLauncherOpen: (open) => set(() => ({ open })),
        setLastUsedImage: (cluster, image) =>
          set((state) => ({
            lastUsedImages: {
              ...state.lastUsedImages,
              [cluster]: image
            }
          })),
        setLastUsedWorkbench: (workbench, ts) =>
          set((state) => {
            const wbs = new Map(state.lastUsedWorkbenches)
            wbs.set(workbench, ts)
            return { lastUsedWorkbenches: wbs }
          })
      }),
      {
        name: "launcher-store",
        // Limit which properties are persisted
        partialize: (state) => ({
          lastUsedImages: state.lastUsedImages,
          lastUsedWorkbenches: state.lastUsedWorkbenches
        }),
        storage: createJSONStorage(() => localStorage, {
          reviver: (key, value) => {
            const wbSchema = z.tuple([z.enum(Workbenches), z.number()]).array()
            switch (key) {
              case "lastUsedWorkbenches": {
                try {
                  return new Map(wbSchema.parse(value))
                } catch (_err) {
                  return new Map()
                }
              }
            }
            return value
          },
          replacer: (key, value) => {
            switch (key) {
              case "lastUsedWorkbenches": {
                return Array.from((value as Map<Workbench, number>).entries())
              }
            }
            return value
          }
        })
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
