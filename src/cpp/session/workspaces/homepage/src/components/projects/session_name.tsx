import { useCallback, useEffect, useRef, useState, type Ref } from "react"
import { CheckIcon, XIcon } from "lucide-react"
import { Button } from "../ui/button"
import { Pencil } from "../icons/pencil"
import { LoadingSpinner } from "../icons/loading_spinner"
import type { SessionRow } from "./projects_table"
import { Input } from "@/components/ui/input"
import { cn } from "@/lib/utils"
import { useRenameSession } from "@/lib/api/mutations"
import { useLauncherStore } from "@/launcher/launcher_store"
import { useSettingsStore } from "@/lib/settings"
import { navigate } from "@/lib/navigation"

export interface SessionNameProps {
  session: Pick<SessionRow, "id" | "url" | "sessionName" | "status" | "launch_parameters" | "workbench">
}
export function SessionName(props: SessionNameProps) {
  const [editing, setEditing] = useState(false)

  const buttonRef = useRef<HTMLButtonElement>(null)

  return !editing ? (
    <SessionNameTitle
      {...props}
      ref={buttonRef}
      onStartEditing={() => {
        setEditing(true)
      }}
    />
  ) : (
    <SessionNameEditor
      {...props}
      onEndEditing={(refocus) => {
        setEditing(false)
        if (refocus) {
          setTimeout(() => {
            buttonRef.current?.focus()
          })
        }
      }}
    />
  )
}

export function SessionNameTitle({
  session,
  onStartEditing,
  ref: buttonRef
}: SessionNameProps & { ref?: Ref<HTMLButtonElement>; onStartEditing: () => void }) {
  const { url, sessionName } = session
  const { navigationEnabled, interactionEnabled, promptRequired } = session.status ?? {}
  const markSessionUsed = useSettingsStore((state) => state.markSessionUsed)
  const canOpen = navigationEnabled && interactionEnabled

  const setLauncherSession = useLauncherStore((state) => state.setLauncherSession)
  const setLauncherOpen = useLauncherStore((state) => state.setLauncherOpen)

  const SessionComp =
    canOpen && !promptRequired ? (
      <a
        className="whitespace-nowrap text-posit-blue hover:underline"
        href={url}
        title={`join ${sessionName ?? "session"}`}
        onMouseDown={(evt) => {
          if (evt.button === 0 || evt.button === 1) {
            markSessionUsed(session.id)
          }
        }}
        onMouseUp={(evt) => {
          if (evt.button === 0 || evt.button === 1) {
            evt.preventDefault()
            navigate(url, evt.button === 1)
          }
        }}
        target="_blank"
      >
        {sessionName}
      </a>
    ) : canOpen ? (
      <>
        <button
          className="cursor-pointer whitespace-nowrap text-posit-blue hover:underline"
          title={`resume ${sessionName ?? "session"}`}
          onClick={() => {
            setLauncherSession(session)
            setLauncherOpen(true)
          }}
        >
          {sessionName}
        </button>
      </>
    ) : (
      <span>{sessionName}</span>
    )

  return (
    <div className="group relative flex flex-1 items-center justify-between">
      {SessionComp}
      {interactionEnabled && (
        <Button
          ref={buttonRef}
          variant="ghost"
          className="size-8 cursor-pointer opacity-0 group-focus-within:opacity-100 group-hover:opacity-100"
          onClick={() => {
            onStartEditing()
          }}
          aria-label="Rename session"
          title="Rename session"
        >
          <Pencil className="size-6" />
        </Button>
      )}
    </div>
  )
}

export function SessionNameEditor({
  session: { id, sessionName: nameProp },
  onEndEditing
}: SessionNameProps & { onEndEditing: (refocus: boolean) => void }) {
  const [name, setName] = useState(nameProp ?? "")
  const [error, setError] = useState("")

  const { mutateAsync, isPending, reset } = useRenameSession()

  // ---- sync internal state with external props ----
  useEffect(() => {
    setName(nameProp ?? "")
  }, [nameProp])
  // --------

  const inputRef = useCallback((el: HTMLDivElement | null) => {
    if (!el) return
    el.focus()
  }, [])

  const onChange = (e: React.ChangeEvent<HTMLInputElement>) => {
    const value = e.currentTarget.value
    setName(value)

    if (!value.trim()) {
      setError("Session name cannot be empty")
    } else {
      setError("")
    }
  }

  const nameEqual = name.trim() === nameProp

  const handleEndEditing = (refocus: boolean) => {
    // to prevent confusing visual state changes, prevent ending editing while a rename is pending
    if (isPending) {
      return
    }
    onEndEditing(refocus)
  }

  const confirm = async (refocus = false) => {
    if (nameEqual) {
      return
    }
    try {
      await mutateAsync({ id, name: name })
      onEndEditing(refocus)
    } catch (_err) {
      setError("Failed to rename session")
    } finally {
      reset()
    }
  }

  return (
    <div className="relative flex-1">
      <div
        aria-disabled={isPending}
        className={cn(
          "group -my-[1px] flex items-center justify-stretch rounded-sm border border-input bg-input/50 transition-colors",
          "high-c:bg-input/15",
          error && "border-destructive",
          isPending && "pointer-events-none opacity-50"
        )}
        onBlur={(e) => {
          if (e.currentTarget.contains(e.relatedTarget as Node)) {
            return
          }
          handleEndEditing(false)
        }}
        tabIndex={-1}
        onKeyDown={async (e) => {
          switch (e.key) {
            case "Escape":
              e.preventDefault()
              handleEndEditing(true)
              break
          }
        }}
      >
        <Input
          ref={inputRef}
          value={name}
          className="z-10 h-8 flex-1 border-none bg-transparent dark:bg-transparent"
          onChange={onChange}
          onKeyDown={async (e) => {
            switch (e.key) {
              case "Enter":
                e.preventDefault()
                await confirm(true)
                break
            }
          }}
        />

        {!isPending && (
          <Button
            variant="ghost"
            disabled={!!error || nameEqual}
            className="size-8 cursor-pointer text-positive disabled:text-muted-foreground"
            onClick={() => {
              confirm()
            }}
            onKeyDown={async (e) => {
              switch (e.key) {
                case "Enter":
                case " ":
                  e.preventDefault()
                  confirm(true)
                  break
              }
            }}
            aria-label="Confirm rename"
            title="Confirm rename"
          >
            <CheckIcon />
          </Button>
        )}
        {isPending && <LoadingSpinner className="mx-2" />}
        <Button
          variant="ghost"
          disabled={isPending}
          className="size-8 cursor-pointer text-destructive opacity-0 opacity-100 group-focus-within:opacity-100 group-hover:opacity-100"
          onClick={() => {
            handleEndEditing(false)
          }}
          onKeyDown={async (e) => {
            switch (e.key) {
              case "Enter":
              case " ":
                e.preventDefault()
                handleEndEditing(true)
                break
            }
          }}
          aria-label="Cancel rename"
          title="Cancel rename"
        >
          <XIcon />
        </Button>
      </div>
      {error && <div className="w-full basis-full text-destructive">{error}</div>}
    </div>
  )
}
