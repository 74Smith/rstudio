import { cn } from "@/lib/utils"
import { type VariantProps, cva } from "class-variance-authority"
import React from "react"

const iconVariants = cva("p-0 pointer-events-none fill-none stroke-current stroke-2", {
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

export interface IconProps extends React.SVGProps<SVGSVGElement>, VariantProps<typeof iconVariants> {
  /*
   * the width and height of the svg viewBox from the file itself.
   * These should all be standardized to 32x32
   */
  h?: number
  w?: number

  children?: React.ReactNode
}

export const Icon = React.forwardRef<SVGSVGElement, IconProps>(
  ({ w = 32, h = 32, size, className, children, ...props }, ref) => {
    return (
      <svg
        viewBox={`0 0 ${w.toString()} ${h.toString()}`}
        ref={ref}
        role="presentation"
        className={cn(iconVariants({ size: size, className }))}
        {...props}
      >
        {children}
      </svg>
    )
  }
)
