import { createContext } from "react"
import LauncherClient from "./launcher_client"
import { ApiClient } from "@/lib/api"

export const LauncherContext = createContext(new LauncherClient(new ApiClient()))
