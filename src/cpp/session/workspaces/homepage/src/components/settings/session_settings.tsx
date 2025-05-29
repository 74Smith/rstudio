import { CheckboxButton, type CheckboxButtonProps } from "@/components/ui/checkbox_button"
import { useSettings } from "@/lib/settings/settings_provider"
import { useCallback } from "react"
import { LockIcon } from "lucide-react"

export function AutoJoin(props: CheckboxButtonProps) {
  const { autoJoin, setAutoJoin } = useSettings()
  return (
    <CheckboxButton
      {...props}
      checked={autoJoin}
      id="modal-auto-join-button"
      onClick={() => {
        setAutoJoin(!autoJoin)
      }}
      onCheckedChange={setAutoJoin}
    >
      Join session when ready
    </CheckboxButton>
  )
}

export function SessionNotify(props: CheckboxButtonProps) {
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

  return (
    <CheckboxButton
      {...props}
      disabled={!!props.disabled || disableNotifications}
      checked={sessionNotify}
      id="modal-notification-button"
      onClick={() => {
        onSetNotify(!sessionNotify)
      }}
      onCheckedChange={(checked) => {
        onSetNotify(checked)
      }}
    >
      Send notification when ready
      {disableNotifications && <LockIcon className="size-4" />}
    </CheckboxButton>
  )
}
