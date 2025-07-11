import { useMemo, useRef } from "react"
import { ToastComponent } from "./toast_component"
import { useModel } from "@/lib/api/queries"
import { useCounter } from "@/hooks/use_counter"
import { useSettingsStore } from "@/lib/settings/settings_store"

// Hook that returns the session with the given id
const useSession = (sessionId?: string) => {
  const { data } = useModel({ enabled: sessionId !== undefined })
  return data?.sessions.find((session) => session.id === sessionId)
}

// Hook that automatically opens the session when it starts running
const useAutoJoinToast = (sessionId?: string) => {
  // Ref to track if we've already redirected
  const redirected = useRef(false)
  const session = useSession(sessionId)
  const activityState = useMemo(() => session?.activity_state, [session?.activity_state])
  const markSessionUsed = useSettingsStore((state) => state.markSessionUsed)

  if (session && activityState === "running" && !redirected.current) {
    markSessionUsed(session.id)
    window.location.assign(session.url)
    redirected.current = true
    return
  }
}

export function AutoJoinToast({ id, sessionId }: { id: string | number; sessionId: string }) {
  useAutoJoinToast(sessionId)
  const count = useCounter()

  return (
    <ToastComponent
      id={id}
      title="Starting Session"
      description={
        <>
          <span className="inline-block">Session will open when ready. ({count}s)</span>
          <span className="mt-2 inline-block">
            Press <span className="rounded border bg-secondary p-1 font-medium">ESCAPE</span> or click "Cancel" to
            remain on this page.
          </span>
        </>
      }
      button={{
        label: "Cancel",
        onClick: () => void 0
      }}
    />
  )
}
