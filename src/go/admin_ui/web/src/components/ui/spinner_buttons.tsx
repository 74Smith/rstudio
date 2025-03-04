import React from "react"
import { Button } from "./button"
import { Icon } from "./icon"
import { cn } from "@/lib/utils"

import chev_lg from "@/icons/chev_lg.svg?no-inline"

export interface SpinnerButtonsProps extends React.HTMLAttributes<HTMLDivElement> {
  controls?: string
  onIncrement: (delta: number) => void
}

export function SpinnerButtons({ onIncrement, className, controls, ...props }: SpinnerButtonsProps) {
  return (
    <div {...props} className={cn("flex flex-col justify-center", className)}>
      <Button
        className="flex-1 p-0"
        size="icon"
        variant="ghost"
        tabIndex={-1}
        onClick={() => {
          onIncrement(1)
        }}
        aria-controls={controls}
      >
        <Icon url={chev_lg} gid="chevron" size="xsm" className="translate-y-1/6" />
      </Button>
      <Button
        className="flex-1 p-0"
        size="icon"
        variant="ghost"
        tabIndex={-1}
        onClick={() => {
          onIncrement(-1)
        }}
        aria-controls={controls}
      >
        <Icon url={chev_lg} gid="chevron" size="xsm" className="-translate-y-1/6 rotate-180" />
      </Button>
    </div>
  )
}
