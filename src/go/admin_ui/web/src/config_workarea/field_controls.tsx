import { Button } from "@/components/ui/button"
import { Icon } from "@/components/ui/icon"
import { Toggle } from "@/components/ui/toggle"

import icon_x from "@/icons/x.svg?no-inline"
import undo from "@/icons/undo.svg?no-inline"
import { cn } from "@/lib/utils"

export interface FieldControlsProps {
  showUndo?: boolean
  enableUndo?: boolean
  onUndo?: () => void

  showClear?: boolean
  enableClear?: boolean
  onMarkClear?: () => void
  markCleared?: boolean
}

export function FieldControls({
  showUndo = true,
  enableUndo = true,
  onUndo,

  showClear = true,
  enableClear = true,
  onMarkClear,
  markCleared
}: FieldControlsProps) {
  return (
    <>
      {!showClear ? (
        <div className="size-9" />
      ) : (
        <Button
          disabled={!enableClear}
          variant="ghost"
          aria-label="Clear field"
          className={cn(
            "not-disabled:group-hover:opacity-100 group-has-focus:opacity-100 size-9 opacity-20 disabled:opacity-20",
            markCleared && "bg-destructive text-destructive-foreground hover:bg-destructive/80 opacity-100"
          )}
          onClick={onMarkClear}
        >
          <Icon url={icon_x} gid="x" />
        </Button>
      )}
      {!showUndo ? (
        <div className="size-9" />
      ) : (
        <Button
          disabled={!enableUndo}
          aria-label="Reset changes"
          variant="ghost"
          className="not-disabled:group-hover:opacity-100 group-has-focus:opacity-100 size-9 opacity-20 disabled:opacity-20"
          onClick={onUndo}
        >
          <Icon url={undo} gid="undo" />
        </Button>
      )}
    </>
  )
}
