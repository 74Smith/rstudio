import React from "react"
import { Snowflake, toValidIdentifier } from "./snowflake"
import { useState } from "react"
import { Button } from "@/components/ui/button"
import { Input } from "@/components/ui/input"
import { PlusIcon } from "lucide-react"

export interface SnowflakeAddRoleProps {
  accountId: string
  displayName?: string
  snowflake: Snowflake
}

export function SnowflakeAddRole({ accountId, displayName = accountId, snowflake }: SnowflakeAddRoleProps) {
  const [role, setRole] = useState("")

  const onAddRoleNameInput = (evt: React.ChangeEvent<HTMLInputElement>) => {
    const roleName = evt.currentTarget.value
    setRole(roleName)
  }

  const onAddRole = () => {
    if (accountId === "") {
      return
    }
    const roleName = toValidIdentifier(role)
    setRole("")

    // the reason why this logic is here and not in Snowflake.ts is because
    // addRole should only be responsible for preventing duplicate roles
    // and not for handling this specific UX case
    const uid = snowflake.getSnowflakeCredUid(accountId, roleName)
    if (uid) {
      snowflake.setActiveCredential(uid)
      snowflake.signIn(uid)
      return
    }

    snowflake.addRole(accountId, roleName)
  }

  return (
    <div className="group flex">
      <Input
        title="Role Name (Optional)"
        placeholder="Role Name (Optional)"
        value={role}
        onInput={onAddRoleNameInput}
        className="-mr-px flex-1 rounded-sm rounded-r-none"
      />
      <Button
        data-action="submit-add-role"
        variant="outline"
        className="group relative w-12 rounded-l-none group-hover:w-26 hover:w-26"
        onClick={onAddRole}
        title={`Add Role to ${displayName}`}
        aria-label={`Add Role to ${displayName}`}
      >
        <div className="opacity-100 transition-all duration-100 group-hover:opacity-0">
          <PlusIcon />
        </div>
        <div className="absolute inset-0 flex items-center justify-center opacity-0 transition-all duration-100 group-hover:opacity-100">
          Add Role
        </div>
      </Button>
    </div>
  )
}
