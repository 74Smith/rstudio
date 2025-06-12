import { createContext } from "react"

import type { StoreApi } from "zustand"
import type { LauncherStore } from "./launcher_store"

export const LauncherStoreContext = createContext<StoreApi<LauncherStore> | undefined>(undefined)
