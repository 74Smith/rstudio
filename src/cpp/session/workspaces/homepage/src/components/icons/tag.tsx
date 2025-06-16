import { cn } from "@/lib/utils"
import type { SVGProps } from "react"

export function TagIcon({ className, ...props }: SVGProps<SVGSVGElement>) {
  return (
    <svg
      {...props}
      width="24"
      height="24"
      viewBox="0 0 24 24"
      fill="currentColor"
      fillRule="evenodd"
      className={cn("lucide lucide-tag-icon lucide-tag", className)}
    >
      <path d="M12.586 2.586A2 2 0 0 0 11.172 2H4a2 2 0 0 0-2 2v7.172a2 2 0 0 0 .586 1.414l8.704 8.704a2.426 2.426 0 0 0 3.42 0l6.58-6.58a2.426 2.426 0 0 0 0-3.42zM7.5 7.5m2 0a2 2 0 1 0 -4 0a2 2 0 1 0 4 0z" />
    </svg>
  )
}
