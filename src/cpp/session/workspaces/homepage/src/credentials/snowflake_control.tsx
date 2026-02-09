import React, { useMemo } from "react"
import { useEffect, useState } from "react"
import { ChevronDownIcon, ChevronUpIcon, KeyRoundIcon, RefreshCwIcon } from "lucide-react"
import { Snowflake, getAccountOptions } from "./snowflake"
import { SnowflakeAddRole } from "./snowflake_add_role"
import { OAuthControl } from "./oauth_control"
import { ProviderSection } from "./provider_section"
import { OAuthDetailsDialog } from "./oauth_details_dialog"
import { prettifyName } from "@/lib/formatter"
import type { SnowflakeRole } from "@/lib/api/launcher_types"

import logoUrl from "@/components/icons/snowflake_logo.svg"
import { SelectContent, SelectGroup, SelectItem, SelectLabel } from "@/components/ui/select"
import { Button } from "@/components/ui/button"
import { Collapsible, CollapsibleContent, CollapsibleTrigger } from "@/components/ui/collapsible"
import { useCollapsibleStore } from "@/lib/collapsible"
import type { ZodSnowflakeIntegration } from "@/lib/api/schemas"

export interface SnowflakeControlProps {
  snowflake: Snowflake
  select?: boolean
  className?: string
  canUse?: boolean
}

export function SnowflakeControl({ snowflake, select, className, ...props }: SnowflakeControlProps) {
  const [roles, setRoles] = useState(
    snowflake.credentials.filter((role) => (props.canUse ? snowflake.canUse(role.uid) : true))
  )
  const [roleSelectValue, setRoleSelectValue] = useState(
    snowflake.activeCredential ?? snowflake.getDefaultCredential() ?? ""
  )
  const [refreshing, setRefreshing] = useState(false)

  const [error, setError] = useState(snowflake.apiError?.message)

  const options = useMemo(() => {
    return getAccountOptions(roles)
  }, [roles])

  useEffect(() => {
    const onSetActive = (id?: string) => {
      setRoleSelectValue(id ?? "")
    }

    snowflake.on("set-active-credential", onSetActive)

    return () => {
      snowflake.off("set-active-credential", onSetActive)
    }
  }, [snowflake, roleSelectValue])

  useEffect(() => {
    const onError = (error: string, credential?: string) => {
      if (credential) {
        return
      }
      setError(error)
    }

    const onCredentials = (roles: SnowflakeRole[]) => {
      console.log("SnowflakeControl onCredentials", roles)
      setRoles(roles.filter((role) => (props.canUse ? snowflake.canUse(role.uid) : true)))
    }

    setError(snowflake.apiError?.message)

    snowflake.on("credentials", onCredentials)
    snowflake.on("error", onError)

    return () => {
      snowflake.off("credentials", onCredentials)
      snowflake.off("error", onError)
    }
  }, [snowflake, props.canUse])

  const onRefreshRoles = async () => {
    setError("")
    setRefreshing(true)
    await snowflake.refreshRoles()
    setRefreshing(false)
  }

  if (select) {
    return (
      <SelectContent position="popper" side="bottom" align="end">
        {options.map((account) => (
          <SelectGroup key={account.id}>
            <SelectLabel>{account.display_name ?? prettifyName(account.id)}</SelectLabel>
            {account.roles.length &&
              account.roles.map((role) => (
                <SelectItem key={role.uid} value={role.uid} disabled={snowflake.pendingAddRoles.has(role.uid)}>
                  {role.authenticated && <KeyRoundIcon />}
                  {role.name || "Default Role"}
                </SelectItem>
              ))}
          </SelectGroup>
        ))}
      </SelectContent>
    )
  }

  return (
    <ProviderSection
      title={snowflake.providerName ?? "Snowflake"}
      logo={<SnowflakeLogo />}
      id="rstudio_group_snowflake_account"
      disabled={!options.length}
      error={error}
      clearError={() => setError("")}
      actions={
        snowflake.refreshAllowed && (
          <Button
            variant="ghost"
            disabled={refreshing}
            onClick={onRefreshRoles}
            aria-label="Refresh roles"
            title="Refresh roles"
          >
            <RefreshCwIcon />
          </Button>
        )
      }
    >
      {roles.length ? (
        options.map((account) => (
          <SnowflakeAccountControl
            key={account.id}
            title={account.display_name ?? prettifyName(account.id)}
            snowflake={snowflake}
            roles={account.roles}
            details={snowflake.accounts.get(account.id)}
          >
            <SnowflakeAddRole
              accountId={account.id}
              displayName={account.display_name ?? prettifyName(account.id)}
              snowflake={snowflake}
            />
          </SnowflakeAccountControl>
        ))
      ) : (
        <div>No Snowflake roles or accounts available</div>
      )}
    </ProviderSection>
  )
}

function SnowflakeAccountControl({
  snowflake,
  title,
  roles,
  details,
  children
}: {
  snowflake: Snowflake
  title: string
  roles: SnowflakeRole[]
  details?: ZodSnowflakeIntegration
  children?: React.ReactNode
}) {
  const id = useMemo(() => `${snowflake.providerName ?? "snowflake"}-${title}`, [snowflake, title])
  const collapsedIds = useCollapsibleStore((state) => state.ids)
  const expanded = !collapsedIds.includes(id)
  const setCollapsed = useCollapsibleStore((state) => state.setCollapsed)

  const onClick = () => {
    setCollapsed(id, expanded)
  }

  return (
    <div className="not-first:mt-6">
      <Collapsible open={expanded}>
        <div className="flex items-center gap-2">
          <CollapsibleTrigger
            onClick={onClick}
            title={`${expanded ? "Collapse" : "Expand"} ${title} controls`}
            aria-label={`${expanded ? "Collapse" : "Expand"} ${title} controls`}
            aria-controls={id}
            asChild
          >
            <Button variant="ghost">{expanded ? <ChevronUpIcon /> : <ChevronDownIcon />}</Button>
          </CollapsibleTrigger>
          <h4 className="font-bold">{title}</h4>
          {details && <OAuthDetailsDialog {...details} />}
        </div>
        <div>
          <CollapsibleContent id={id} variant="animated">
            {roles.map((role) => {
              return (
                <OAuthControl
                  key={role.uid}
                  title={role.name || "Default Role"}
                  credentialId={role.uid}
                  provider={snowflake}
                />
              )
            })}
            {children}
          </CollapsibleContent>
        </div>
      </Collapsible>
    </div>
  )
}

export const SnowflakeLogo = ({ grey }: { grey?: boolean }) => (
  <img
    alt=""
    src={logoUrl}
    style={{ filter: grey ? "saturate(0)" : undefined }}
    className="size-6"
    aria-hidden="true"
  />
)
