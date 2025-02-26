import { cn } from "@/lib/utils"
import { type VariantProps, cva } from "class-variance-authority"
import React from "react"

export interface IconProps extends React.SVGProps<SVGSVGElement> {
  /*
   * the width and height of the svg viewBox from the file itself.
   * These should all be standardized to 32x32
   */
  h?: number
  w?: number

  // the URL to the svg asset. Use with the `?no-inline` suffix on imports to force reuse instead of inlining
  url: string

  // gid is the id of the svg group or element that will be used from the URL
  gid: string
}

const iconVariants = cva("pointer-events-none fill-none stroke-current stroke-2", {
  variants: {
    size: {
      default: "size-[32px]",
      sm: "size-[24px]",
      xsm: "size-[16px]"
    }
  },
  defaultVariants: {
    size: "default"
  }
})

export const Icon = React.forwardRef<SVGSVGElement, IconProps & VariantProps<typeof iconVariants>>(
  ({ w = 32, h = 32, size, className, url, gid, ...props }, ref) => {
    return (
      <svg
        viewBox={`0 0 ${w.toString(10)} ${h.toString(10)}`}
        ref={ref}
        role="presentation"
        className={cn(iconVariants({ size: size, className }))}
        {...props}
      >
        <use href={`${url}#${gid}`} />
      </svg>
    )
  }
)
