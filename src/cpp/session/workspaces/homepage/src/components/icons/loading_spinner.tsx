import React from "react"
import { cn } from "@/lib/utils"

import "./loading_spinner.css"

export function LoadingSpinner({ className, ...props }: React.HTMLAttributes<SVGElement>) {
  return (
    <svg
      className={cn("size-5", className, "animate-(--loading-state-spin) stroke-current")}
      style={{ strokeDasharray: "40 60" }}
      strokeLinecap="round"
      viewBox="0 0 24 24"
      role="progressbar"
      {...props}
    >
      <circle cx="12" cy="12" r="10" fill="none" strokeWidth="3" pathLength="100" />
    </svg>
  )
}
