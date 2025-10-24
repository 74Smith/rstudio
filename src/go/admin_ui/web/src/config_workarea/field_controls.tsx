import { Button } from "@/components/ui/button"

import { Undo } from "@/icons/undo"
import { X } from "@/icons/x"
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
          data-testid="clear-field-button"
          disabled={!enableClear}
          variant="fieldControl"
          size="icon"
          aria-label="Clear field"
          title="Clear field"
          className={cn(
            markCleared && "bg-destructive text-destructive-foreground hover:bg-destructive/80 opacity-100"
          )}
          onClick={onMarkClear}
        >
          <X size="sm" />
        </Button>
      )}
      {!showUndo ? (
        <div className="size-9" />
      ) : (
        <Button
          data-testid="reset-field-button"
          disabled={!enableUndo}
          title="Reset changes"
          aria-label="Reset changes"
          variant="fieldControl"
          size="icon"
          onClick={onUndo}
        >
          <Undo size="sm" />
        </Button>
      )}
    </>
  )
}
