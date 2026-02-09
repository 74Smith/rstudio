import React, { type JSX, useCallback, useEffect, useId, useMemo, useState } from "react"
import { ChevronDownIcon, CircleIcon, CircleAlertIcon, CircleCheckIcon } from "lucide-react"
import { SelectIcon, SelectTrigger } from "@radix-ui/react-select"
import { AwsControl, AwsLogo } from "./aws_control"
import { Credential } from "./credential"
import { DatabricksControl, DatabricksLogo } from "./databricks_control"
import { SnowflakeControl, SnowflakeLogo } from "./snowflake_control"

import type { Databricks } from "./databricks"
import type { AWS } from "./aws"
import type { Snowflake } from "./snowflake"
import type { CustomOAuth } from "./custom_oauth"
import { cn } from "@/lib/utils"
import { LockCircleFill } from "@/components/icons/lock_circle_fill"
import { Select } from "@/components/ui/select"

import { LoadingSpinner } from "@/components/icons/loading_spinner"

export interface CredentialSelectionProps extends React.HTMLProps<HTMLDivElement> {
  aws?: AWS
  databricks?: Databricks
  snowflake?: Snowflake
  customOAuth?: CustomOAuth
}

export function CredentialSelection({
  aws,
  databricks,
  snowflake,
  customOAuth: _customOAuth,
  ...props
}: CredentialSelectionProps) {
  return (
    <div {...props} className="flex grow basis-0">
      {aws && (
        <SelectButton
          logo={AwsLogo}
          provider={aws as Credential}
          select={<AwsControl select aws={aws} />}
          id="aws-credential-selection"
          title={"AWS Credential Selection"}
          aria-label="AWS Credential Selection"
        />
      )}
      {databricks && (
        <SelectButton
          logo={DatabricksLogo}
          provider={databricks as Credential}
          select={<DatabricksControl select databricks={databricks} />}
          id="databricks-credential-selection"
          title={"Databricks Credential Selection"}
          aria-label="Databricks Credential Selection"
        />
      )}
      {snowflake && (
        <SelectButton
          logo={SnowflakeLogo}
          provider={snowflake as Credential}
          select={<SnowflakeControl select snowflake={snowflake} />}
          id="snowflake-credential-selection"
          title={"Snowflake Credential Selection"}
          aria-label="Snowflake Credential Selection"
        />
      )}
    </div>
  )
}

interface SelectButtonProps {
  logo: ({ grey }: { grey?: boolean }) => JSX.Element
  select: React.ReactNode
  provider: Credential
}

function SelectButton({
  logo: Logo,
  select,
  provider,
  ...rest
}: SelectButtonProps & React.HTMLAttributes<HTMLDivElement>) {
  const [showProvider, setShowProvider] = useState(!!provider.credentials.length)
  const [showSelection, setShowSelection] = useState(provider.credentials.length > 1)
  const [usingProvider, setUsingProvider] = useState(provider.use)
  const [activeCredential, setActiveCredential] = useState(provider.activeCredential)
  const [canAuthenticate, setCanAuthenticate] = useState(provider.canAuthenticate())
  const [credentialExists, setCredentialExists] = useState(provider.exists())
  const [pending, setPending] = useState(provider.pending(activeCredential ?? ""))

  useEffect(() => {
    const onSignInEvent = () => {
      setPending(provider.pending(activeCredential ?? ""))
    }

    provider.on("start-sign-in", onSignInEvent)
    provider.on("end-sign-in", onSignInEvent)

    onSignInEvent()
    setCanAuthenticate(provider.canAuthenticate())
    setCredentialExists(provider.exists())
    setUsingProvider(provider.canUse(activeCredential) ? provider.use : false)

    return () => {
      provider.off("start-sign-in", onSignInEvent)
      provider.off("end-sign-in", onSignInEvent)
    }
  }, [provider, activeCredential])

  useEffect(() => {
    const onUse = (use: boolean) => {
      setUsingProvider(use)
      setCredentialExists(provider.exists())
      setCanAuthenticate(provider.canAuthenticate())
    }

    const onSetActiveCredential = (credential?: string) => {
      setActiveCredential(credential)
      setCredentialExists(provider.exists(credential))
      setCanAuthenticate(provider.canAuthenticate(credential))
    }

    const onCredentials = (credentials: unknown[]) => {
      setShowProvider(!!credentials.length)
      setShowSelection(credentials.length > 1)
      setCanAuthenticate(provider.canAuthenticate())
      setCredentialExists(provider.exists())
    }

    provider.on("credentials", onCredentials)
    provider.on("set-use-credential", onUse)
    provider.on("set-active-credential", onSetActiveCredential)

    return () => {
      provider.off("credentials", onCredentials)
      provider.off("set-use-credential", onUse)
      provider.off("set-active-credential", onSetActiveCredential)
    }
  }, [provider])

  const stateIcon = useMemo(() => {
    const className = "absolute top-2 left-2 size-[22px]"

    if (pending) {
      return <LoadingSpinner className={cn("credential-state", className)} />
    }

    let icon = <CircleIcon size="22px" />
    if (usingProvider) {
      icon = <CircleCheckIcon size="22px" />
    } else if (canAuthenticate) {
      return <LockCircleFill className={cn("credential-state", className, "fill-current")} />
    } else if (!credentialExists) {
      icon = <CircleAlertIcon size="22px" />
    }

    return <div className={cn("credential-state", className)}>{icon}</div>
  }, [usingProvider, canAuthenticate, pending, credentialExists])

  const tooltip = useMemo(() => {
    const name = provider.getCredentialName(activeCredential) ?? provider.providerName ?? "Credential"
    if (!credentialExists) {
      return "Selected credential is invalid"
    } else if (pending) {
      return `Pending sign-in to ${name}`
    } else if (canAuthenticate) {
      return `Not signed in. Click to sign in to ${name}`
    } else if (usingProvider) {
      return `Enabled. Click to disable ${name}`
    }

    return `Disabled. Click to enable ${name}`
  }, [usingProvider, canAuthenticate, pending, activeCredential, credentialExists, provider])

  const ariaLabel = useMemo(() => {
    const label = rest["aria-label"] ?? provider.providerName ?? "Credential"
    if (!credentialExists) {
      return `${label} - Selected credential is invalid`
    } else if (pending) {
      return `${label} - Pending sign-in`
    } else if (canAuthenticate) {
      return `${label} - Not signed in`
    } else if (usingProvider) {
      return `${label} - Enabled`
    }

    return `${label} - Disabled`
  }, [usingProvider, canAuthenticate, pending, rest, credentialExists, provider])

  const notSignedIn = canAuthenticate || !credentialExists

  const onClick = useCallback(async () => {
    provider.setUseCredential(!usingProvider)
    if (usingProvider) {
      return
    }
    const credential = provider.activeCredential
    if (provider.canAuthenticate(credential)) {
      await provider.signIn(credential)
      if (provider.activeCredential !== credential) {
        return
      }
      provider.setUseCredential(true, credential)
    }
  }, [provider, usingProvider])

  const onInput = (value: string) => {
    // only set the value to something else if it exists
    if (!provider.exists(value)) {
      return
    }
    provider.setActiveCredential(value)
  }

  const id = useId()

  return !showProvider ? null : (
    <Select onValueChange={onInput} value={activeCredential}>
      <div
        className={cn(
          "relative grid flex-1 cursor-pointer border border-input bg-input/30 outline-none first:-mr-px first:rounded-l-md last:rounded-r-md hover:bg-input/50",
          "high-c:bg-input/15 high-c:hover:bg-input/50",
          "focus-visible:border-ring focus-visible:ring-[3px] focus-visible:ring-ring/30",
          usingProvider && "active border-primary bg-input/80 hover:bg-input"
        )}
        {...rest}
        style={{
          gridTemplateAreas: "'logo arrow'' name arrow'",
          gridTemplateColumns: `1fr ${showSelection ? "1.5rem" : "0"}`,
          gridTemplateRows: "1fr min-content"
        }}
      >
        <button
          aria-label={ariaLabel}
          aria-pressed={notSignedIn ? undefined : usingProvider}
          aria-describedby={rest.id ? `${rest.id}-label` : id}
          title={tooltip}
          onClick={onClick}
          className="col-start-1 row-span-full grid grid-cols-subgrid grid-rows-subgrid items-center justify-items-center gap-1 rounded-none border-r border-r-input/50 p-2"
        >
          <div>
            <Logo grey={notSignedIn} />
          </div>
          <div
            id={rest.id ? `${rest.id}-label` : id}
            className="credential-name w-full overflow-hidden text-center text-ellipsis whitespace-nowrap"
          >
            {provider.getCredentialName(activeCredential)}
            {stateIcon}
          </div>
        </button>
        {showSelection && (
          <SelectTrigger
            className="flex h-full w-full items-center justify-center"
            style={{ gridArea: "arrow" }}
            title={`Select${provider.providerName ? ` ${provider.providerName} ` : " "}credential`}
            aria-label={`Select${provider.providerName ? ` ${provider.providerName} ` : " "}credential`}
            data-testid="credential-dropdown-arrow"
          >
            <SelectIcon asChild>
              <ChevronDownIcon className="size-4 opacity-50" />
            </SelectIcon>
          </SelectTrigger>
        )}
      </div>
      {showSelection && select}
    </Select>
  )
}
