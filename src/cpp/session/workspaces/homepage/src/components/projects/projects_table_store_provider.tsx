import { createContext } from "react"
import type { StoreApi } from "zustand"
import type { ProjectsTableStore } from "./projects_table_store"

export const ProjectsTableStoreContext = createContext<StoreApi<ProjectsTableStore> | undefined>(undefined)
