import React from "react"
import { useEffect, useState } from "react"
import { KeyRoundIcon } from "lucide-react"
import { Databricks } from "./databricks"
import { OAuthControl } from "./oauth_control"
import { ProviderSection } from "./provider_section"
import { prettifyName } from "@/lib/formatter"
import { SelectContent, SelectGroup, SelectItem } from "@/components/ui/select"

import logoUrl from "@/components/icons/databricks_logo.svg"
import type { ZodDatabricksIntegration } from "@/lib/api/schemas"

export interface DatabricksControlProps {
  databricks: Databricks
  select?: boolean
  className?: string
  canUse?: boolean
}

export function DatabricksControl({ databricks, select, className, ...props }: DatabricksControlProps) {
  const [instances, setInstances] = useState<ZodDatabricksIntegration[]>(
    databricks.credentials.filter((instance) => (props.canUse ? databricks.canUse(instance.url) : true))
  )
  const [error, setError] = useState(databricks.apiError?.message)

  useEffect(() => {
    const onError = (error: string, credential?: string) => {
      if (credential) {
        return
      }
      setError(error)
    }

    const onCredentials = (instances: ZodDatabricksIntegration[]) => {
      setInstances(instances.filter((instance) => (props.canUse ? databricks.canUse(instance.url) : true)))
    }

    setError(databricks.apiError?.message)

    databricks.on("credentials", onCredentials)
    databricks.on("error", onError)

    return () => {
      databricks.off("credentials", onCredentials)
      databricks.off("error", onError)
    }
  }, [databricks, props.canUse])

  if (select) {
    return (
      <SelectContent position="popper" side="bottom" align="end">
        <SelectGroup>
          {instances.map((instance) => (
            <SelectItem key={instance.url} value={instance.url}>
              {instance.authenticated && <KeyRoundIcon />}
              {`${prettifyName(instance.display_name ?? instance.name)} (${instance.url})`}
            </SelectItem>
          ))}
        </SelectGroup>
      </SelectContent>
    )
  }

  return (
    <ProviderSection
      title={databricks.providerName ?? "Databricks"}
      logo={<DatabricksLogo />}
      id="rstudio_group_databricks_workspace"
      disabled={!instances.length}
      error={error}
      clearError={() => setError("")}
    >
      <div>
        {instances.length ? (
          instances.map((instance) => (
            <OAuthControl
              key={instance.url}
              title={`${prettifyName(instance.display_name ?? instance.name)} (${instance.url})`}
              credentialId={instance.url}
              provider={databricks}
              details={{ ...instance, display_name: prettifyName(instance.display_name ?? instance.name) }}
            />
          ))
        ) : (
          <div>No Databricks instances available</div>
        )}
      </div>
    </ProviderSection>
  )
}

export const DatabricksLogo = ({ grey, ...props }: { grey?: boolean } & React.SVGProps<SVGSVGElement>) => (
  <svg
    style={{ filter: grey ? "saturate(0)" : undefined }}
    className="size-6"
    viewBox="0 0 22 22"
    aria-hidden="true"
    {...props}
  >
    <use href={`${logoUrl}#logo`} />
  </svg>
)
