import { useContext } from "react"
import { LauncherContext } from "./launcher_context"
import type LauncherClient from "./launcher_client"

export function useLauncherClient(): LauncherClient {
  return useContext(LauncherContext)
}
