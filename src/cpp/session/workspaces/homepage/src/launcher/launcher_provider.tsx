import { createContext } from "react"
import LauncherClient from "./launcher_client"
import { ApiClient } from "@/lib/api/api_client"

export const LauncherContext = createContext(
  new LauncherClient({ username: "", emptyProjectId: "", apiClient: new ApiClient() })
)
