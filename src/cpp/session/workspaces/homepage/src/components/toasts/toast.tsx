import { toast as sonnerToast, type ExternalToast } from "sonner"
import { ToastComponent, type ToastProps } from "./toast_component"
import { AutoJoinToast } from "./auto_join_toast"
import { AbnormalExitsToast, type AbnormalExitsToastProps } from "./abnormal_exits_toast"

import "./toast.css"

export function toast(toast: Omit<ToastProps, "id">, options?: ExternalToast) {
  return sonnerToast.custom(
    (id) => (
      <ToastComponent
        id={id}
        title={toast.title}
        description={toast.description}
        button={
          toast.button && {
            label: toast.button.label,
            onClick: toast.button.onClick
          }
        }
      />
    ),
    options
  )
}

export function autoJoinToast(sessionId: string) {
  return sonnerToast.custom((id) => <AutoJoinToast id={id} sessionId={sessionId} />, {
    duration: Infinity
  })
}

export function abnormalExitsToast({ id, ...props }: AbnormalExitsToastProps) {
  return sonnerToast.custom((id) => <AbnormalExitsToast id={id} {...props} />, {
    duration: Infinity,
    id // fixes the id to a static value to prevent multiple toasts from stacking
  })
}
