import { useEffect } from "react"
import { toast } from "./toasts/toast"
import { useLoadCodeOssDb, useModel } from "@/lib/api/queries"
import { Positron, VSCode } from "@/lib/workbenches"
import { CLEAR_POSITRON_DB_ON_LOGOUT, CLEAR_VSCODE_DB_ON_LOGOUT } from "@/lib/constants"
import { log } from "@/lib/logging"

export function CodeOssDbManager() {
  const { data: model } = useModel()
  const { isError: vsCodeDbError } = useLoadCodeOssDb(VSCode)
  const { isError: positronDbError } = useLoadCodeOssDb(Positron)

  // set the local storage items for clearing vsCode and Positron user states, used by
  // other scripts in the same domain so this is a required step
  useEffect(() => {
    // true is the default state, even if the model isn't loaded yet
    localStorage.setItem(
      CLEAR_VSCODE_DB_ON_LOGOUT,
      !model ? "true" : (model.clear_vscode_db_on_logout ?? true) ? "true" : "false"
    )
    localStorage.setItem(
      CLEAR_POSITRON_DB_ON_LOGOUT,
      !model ? "true" : (model.clear_positron_db_on_logout ?? true) ? "true" : "false"
    )
  }, [model])

  useEffect(() => {
    if (vsCodeDbError) {
      log.error("Error loading VS Code user database")
      // Handle the error, e.g., show a notification or log it
      toast({
        title: "VS Code",
        description: "Failed to load the VS Code user state. Previous user settings are not be available."
      })
    }
  }, [vsCodeDbError])

  useEffect(() => {
    if (positronDbError) {
      log.error("Error loading Positron user database")
      // Handle the error, e.g., show a notification or log it
      toast({
        title: "Positron",
        description: "Failed to load the Positron user state. Previous user settings are not be available."
      })
    }
  }, [positronDbError])

  return null
}
