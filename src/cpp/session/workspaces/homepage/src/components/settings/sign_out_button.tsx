import { LogOutIcon } from "lucide-react"
import { useRef } from "react"
import { DropdownMenuItem } from "../ui/dropdown_menu"
import { Button } from "@/components/ui/button"
import { env } from "@/env"
import { useClearCodeOssDbs } from "@/lib/api/mutations"
import { SERVER } from "@/lib/api"

/**
 * Sign out component in the form of a button.
 */
export function SignOutButton() {
  const clearCodeOssDbs = useClearCodeOssDbs()
  const ref = useRef<HTMLFormElement>(null)
  return (
    <form
      ref={ref}
      action={SERVER("auth-sign-out")}
      method="POST"
      className="justiy-center flex"
      onSubmit={(e) => {
        e.preventDefault()
        const target = ref.current
        clearCodeOssDbs().then(() => {
          target?.submit()
        })
      }}
    >
      <input type="hidden" name="rs-csrf-token" value={window.workbench?.csrfToken ?? env.PUBLIC_CSRF_TOKEN} />
      <Button type="submit">Sign Out</Button>
    </form>
  )
}

/**
 * Sign out component as a dropdown menu item.
 *
 * These components are very similar, but to combine them into a single component would require
 * more effort than it is worth.
 */
export function DropdownMenuItemSignOut() {
  const clearCodeOssDbs = useClearCodeOssDbs()
  const ref = useRef<HTMLFormElement>(null)
  const onSubmit = (e: React.FormEvent) => {
    e.preventDefault()
    const target = ref.current
    clearCodeOssDbs().then(() => {
      target?.submit()
    })
  }

  return (
    <DropdownMenuItem className="w-full" onClick={onSubmit} asChild>
      <form
        ref={ref}
        action={SERVER("auth-sign-out")}
        method="POST"
        className="justiy-center flex items-center gap-2"
        onSubmit={onSubmit}
      >
        <input type="hidden" name="rs-csrf-token" value={window.workbench?.csrfToken ?? env.PUBLIC_CSRF_TOKEN} />
        <LogOutIcon className="size-4" /> Sign Out
      </form>
    </DropdownMenuItem>
  )
}
