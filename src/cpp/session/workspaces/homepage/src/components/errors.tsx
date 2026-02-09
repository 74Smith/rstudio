import { XIcon } from "lucide-react"
import React from "react"
import { Button } from "./ui/button"
import { cn } from "@/lib/utils"

export function Errors({
  error,
  onClear,
  className,
  ...props
}: { error: string; onClear?: () => void } & React.HTMLAttributes<HTMLDivElement>) {
  return (
    <div
      {...props}
      className={cn("decoration error relative rounded-sm bg-destructive/10 text-destructive", className)}
    >
      {onClear && (
        <Button
          variant="ghost"
          className="absolute top-0 right-0"
          onClick={onClear}
          title="Clear errors"
          aria-label="Clear errors"
        >
          <XIcon />
        </Button>
      )}
      {error.split("\n").map((line, i) => (
        <div key={i}>{line}</div>
      ))}
    </div>
  )
}
