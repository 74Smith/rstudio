import * as CollapsiblePrimitive from "@radix-ui/react-collapsible"
import { cva, type VariantProps } from "class-variance-authority"
import { cn } from "@/lib/utils"

import "./collapsible.css"

const collapsibleVariants = cva("", {
  variants: {
    variant: {
      default: "",
      animated:
        "data-[state=open]:animate-(--collapse-show) data-[state=closed]:animate-(--collapse-hide) data-[state=closed]:overflow-hidden data-[state=open]:overflow-visible"
    }
  },
  defaultVariants: {
    variant: "default"
  }
})

function Collapsible({ ...props }: React.ComponentProps<typeof CollapsiblePrimitive.Root>) {
  return <CollapsiblePrimitive.Root data-slot="collapsible" {...props} />
}

function CollapsibleTrigger({ ...props }: React.ComponentProps<typeof CollapsiblePrimitive.CollapsibleTrigger>) {
  return <CollapsiblePrimitive.CollapsibleTrigger data-slot="collapsible-trigger" {...props} />
}

function CollapsibleContent({
  className,
  variant,
  ...props
}: React.ComponentProps<typeof CollapsiblePrimitive.CollapsibleContent> & VariantProps<typeof collapsibleVariants>) {
  return (
    <CollapsiblePrimitive.CollapsibleContent
      data-slot="collapsible-content"
      className={cn(collapsibleVariants({ variant, className }))}
      {...props}
    />
  )
}

export { Collapsible, CollapsibleTrigger, CollapsibleContent }
