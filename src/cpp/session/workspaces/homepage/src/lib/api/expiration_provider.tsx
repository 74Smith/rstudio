import { createContext } from "react"
import type { StoreApi } from "zustand"
import type { ExpirationStore } from "./expiration_store"

export const ExpirationMonitorContext = createContext<StoreApi<ExpirationStore> | undefined>(undefined)
