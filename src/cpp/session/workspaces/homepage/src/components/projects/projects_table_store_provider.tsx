import { createContext } from "react"
import type { ProjectsTableStore } from "./projects_table_store"
import type { StoreApi } from "zustand"

export const ProjectsTableStoreContext = createContext<StoreApi<ProjectsTableStore> | undefined>(undefined)
