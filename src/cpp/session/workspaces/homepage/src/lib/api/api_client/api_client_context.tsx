import { createContext } from "react"
import { ApiClient } from "@/lib/api"

export const ApiClientContext = createContext<ApiClient | undefined>(undefined)
