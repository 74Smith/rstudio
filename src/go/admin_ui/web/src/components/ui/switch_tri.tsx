import * as React from "react"
import * as SwitchPrimitive from "@radix-ui/react-switch"

import { cn } from "@/lib/utils"

export function SwitchTri({
  checked,
  // eslint-disable-next-line @typescript-eslint/unbound-method
  onCheckedChange,
  className,
  ...props
}: React.ComponentProps<typeof SwitchPrimitive.Root>) {
  const state = typeof checked === "undefined" ? "unset" : checked ? "checked" : "unchecked"
  return (
    <SwitchPrimitive.Root
      data-slot="switch"
      data-state={state}
      aria-checked={state === "checked"}
      className={cn(
        "focus-visible:border-ring focus-visible:ring-ring/50 group peer relative inline-flex h-6 w-9 shrink-0 cursor-pointer items-center rounded-full border-2 border-transparent outline-none transition-all focus-visible:ring-[3px] disabled:cursor-not-allowed disabled:opacity-50",
        className
      )}
      {...props}
      onCheckedChange={() => {
        switch (state) {
          case "checked":
            onCheckedChange?.(false)
            break
          case "unset":
          case "unchecked":
            onCheckedChange?.(true)
            break
        }
      }}
    >
      <div
        data-state={state}
        className={cn(
          "shadow-xs border-input bg-input peer absolute bottom-0 right-0 top-0 inline-flex w-9 shrink-0 items-center rounded-full border-2 outline-none transition-all focus-visible:ring-[3px] disabled:cursor-not-allowed",
          state === "unset" && "bg-transparent",
          state === "checked" && "bg-primary border-primary"
        )}
      >
        {" "}
        <SwitchPrimitive.Thumb
          data-slot="switch-thumb"
          data-state={state}
          className={cn(
            "bg-background pointer-events-none block size-4 rounded-full border-0 border-transparent shadow-lg ring-0 transition-all",
            state === "unset" && "bg-input group-hover:bg-primary rounded-1 h-[3px] w-3 translate-x-[85%] border-none",
            state === "unchecked" && "translate-x-0",
            state === "checked" && "translate-x-4"
          )}
        />
      </div>
    </SwitchPrimitive.Root>
  )
}
