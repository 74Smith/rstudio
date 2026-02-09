import { useCallback } from "react"
import { Checkbox } from "../ui/checkbox"
import { Switch } from "@/components/ui/switch"
import { useSettings } from "@/lib/settings"

export function AutoJoin({ comp = "switch", ...props }) {
  const { autoJoin, setAutoJoin } = useSettings()
  const Comp = comp === "switch" ? Switch : Checkbox
  return (
    <Comp
      checked={autoJoin}
      id="modal-auto-join-button"
      onClick={() => {
        setAutoJoin(!autoJoin)
      }}
      onCheckedChange={setAutoJoin}
      title={`${autoJoin ? "Disable" : "Enable"} session auto-join`}
      {...props}
      aria-label={`${autoJoin ? "Disable" : "Enable"} session auto-join`}
    />
  )
}

export function SessionNotify({ comp = "switch", ...props }) {
  const { sessionNotify, setSessionNotify, disableNotifications } = useSettings()

  const onSetNotify = useCallback(
    async (value: boolean, permission?: string) => {
      if (typeof Notification === "undefined") {
        return
      }

      permission ??= Notification.permission

      if (permission === "denied") {
        // always disable notification setting if permission is denied
        setSessionNotify(false)
        return
      }

      if (permission === "granted") {
        setSessionNotify(value)
        return
      }

      // if permission is default, we need to request it
      const result = await Notification.requestPermission()

      // user has closed the request dialog
      // so do not attempt to re-run this function
      if (value && result === "default") {
        return
      }

      onSetNotify(value, result)
    },
    [setSessionNotify]
  )

  const Comp = comp === "switch" ? Switch : Checkbox

  return (
    <Comp
      disabled={!!props.disabled || disableNotifications}
      checked={sessionNotify}
      id="modal-notification-button"
      onClick={() => {
        onSetNotify(!sessionNotify)
      }}
      onCheckedChange={(checked) => {
        onSetNotify(checked)
      }}
      title={`${sessionNotify ? "Disable" : "Enable"} browser notifications`}
      aria-label={`${sessionNotify ? "Disable" : "Enable"} browser notifications`}
      {...props}
    />
  )
}
