import type { ZodRecentProject, ZodSession } from "@/components/projects/utils"
import type { Workbench } from "@/lib/workbenches"
import { create } from "zustand"

export interface LauncherOptions {
  project?: Pick<ZodRecentProject, "id" | "name" | "path">
  session?: Pick<ZodSession, "id" | "launch_parameters" | "url">
  workbenches?: Workbench[]
  workbench?: Workbench
}

export type LauncherState = {
  open: boolean
} & LauncherOptions

interface LauncherActions {
  setLauncherOptions: (options: LauncherOptions) => void
  setLauncherOpen: (open: boolean) => void
}

export const useLauncherStore = create<LauncherState & LauncherActions>()((set) => ({
  project: undefined,
  session: undefined,
  workbenches: [],
  workbench: undefined,
  open: false,
  setLauncherOptions: (options) => set(() => ({ ...options })),
  setLauncherOpen: (open) => set(() => ({ open }))
}))
