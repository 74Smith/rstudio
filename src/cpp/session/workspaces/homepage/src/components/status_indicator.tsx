import { cva } from "class-variance-authority"
import type { StatusColor } from "@/lib/status"
import { cn } from "@/lib/utils"

export interface SessionStatusProps {
  color?: StatusColor
  title?: string
  filled?: boolean
  dot?: boolean
  className?: string
}

export function StatusIndicator({
  color,
  title,
  filled = false,
  dot = true,
  className,
  children
}: React.PropsWithChildren<SessionStatusProps>) {
  const indicator = cva("text-black", {
    variants: {
      color: {
        grey50: "bg-status-grey50",
        gold: "bg-status-gold",
        "orange-super-pale": "bg-status-orange-super-pale",
        "red-orange": "bg-status-red-orange",
        red: "bg-status-red",
        "med-blue": "bg-status-med-blue text-white",
        olive: "bg-status-olive"
      },
      animated: {
        false: null,
        true: "animate-pulse"
      }
    },
    defaultVariants: {
      color: "grey50",
      animated: false
    }
  })
  return (
    <div
      className={cn(filled && indicator({ color }), "flex items-center whitespace-nowrap", className)}
      title={title}
      aria-label={title}
    >
      {children}
      {dot && <span className={cn(indicator({ color }), "mr-[0.4rem] inline-block size-3 rounded-full")} />}
      {title}
    </div>
  )
}
