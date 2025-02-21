import { Button } from "@/components/ui/button"
import { Icon } from "@/components/ui/icon"
import { Toggle } from "@/components/ui/toggle"

import icon_x from "@/icons/x.svg?no-inline"
import undo from "@/icons/undo.svg?no-inline"

export interface FieldControlsProps {
  showUndo?: boolean
  enableUndo?: boolean
  onUndo?: () => void

  showClear?: boolean
  isClearing?: boolean
  enableClear?: boolean
  onMarkClear?: (clear: boolean) => void
}

export function FieldControls({
  showUndo = true,
  enableUndo = true,
  onUndo,

  showClear = true,
  enableClear = true,
  onMarkClear,
  isClearing
}: FieldControlsProps) {
  return (
    <>
      {!showClear ? (
        <div className="size-9" />
      ) : (
        <Toggle
          disabled={!(enableClear ?? true)}
          pressed={isClearing}
          aria-label="Clear field"
          className="not-disabled:group-hover:opacity-100 data-[state=on]:bg-destructive data-[state=on]:text-destructive-foreground group-has-focus:opacity-100 size-9 opacity-20 disabled:opacity-20 data-[state=on]:opacity-100"
          onPressedChange={onMarkClear}
        >
          <Icon url={icon_x} gid="x" />
        </Toggle>
      )}
      {!showUndo ? (
        <div className="size-9" />
      ) : (
        <Button
          disabled={!(enableUndo ?? true)}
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
