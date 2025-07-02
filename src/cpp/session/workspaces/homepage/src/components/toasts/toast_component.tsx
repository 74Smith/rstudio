import React, { useEffect } from "react"
import { toast as sonnerToast } from "sonner"
import { Button } from "@/components//ui/button"

export interface ToastProps {
  id: string | number
  title: string
  description?: React.ReactNode
  actions?: React.ReactNode
  button?: {
    label: string
    onClick?: () => void
  }
}

export function ToastComponent(props: ToastProps) {
  const { title, description, actions, button, id } = props

  // Dismiss the toast when the Escape key is pressed
  useEffect(() => {
    const callback = (event: KeyboardEvent) => {
      if (event.key === "Escape") {
        sonnerToast.dismiss(id)
      }
    }
    document.addEventListener("keydown", callback)

    return () => {
      document.removeEventListener("keydown", callback)
    }
  })

  return (
    <div className="flex w-full items-center gap-5 rounded-lg bg-background p-4 shadow-lg ring-1 md:max-w-[364px]">
      <div className="flex flex-1 items-center">
        <div className="w-full">
          <p className="text-sm font-medium">{title}</p>
          {description ? <p className="mt-1 text-sm">{description}</p> : null}
        </div>
      </div>
      <div>
        {actions}
        {button && (
          <Button
            variant={"outline"}
            size={"sm"}
            onClick={() => {
              button.onClick?.()
              sonnerToast.dismiss(id)
            }}
          >
            {button.label}
          </Button>
        )}
      </div>
    </div>
  )
}
