import { ChevronDownIcon, ChevronUpIcon, InfoIcon, KeyRoundIcon } from "lucide-react"
import { useMemo, useState } from "react"
import { useCredentials } from "./use_credentials"
import { DatabricksLogo } from "./databricks_control"
import { SnowflakeLogo } from "./snowflake_control"
import { Label } from "@/components/ui/label"
import { Collapsible, CollapsibleContent, CollapsibleTrigger } from "@/components/ui/collapsible"
import { cn } from "@/lib/utils"
import { Tooltip, TooltipContent, TooltipTrigger } from "@/components/ui/tooltip"
import { Separator } from "@/components/ui/separator"

export function AvailableCredentials({ className }: { className?: string }) {
  const providers = useCredentials()

  const [open, setOpen] = useState(false)

  const signedInCreds = useMemo(() => {
    const result: [string, string, string][] = []
    const entries = (provider: (typeof providers)[keyof typeof providers]) => {
      const providerName = provider.providerName
      if (!providerName) {
        return
      }
      result.push(
        ...provider
          .getSignedIn()
          .map<[string, string, string]>((cred) => [providerName, cred, provider.getCredentialName(cred)])
      )
    }
    // TODO: re-enable when we support UUIDs for Databricks and Snowflake
    // entries(providers.databricks)
    // entries(providers.snowflake)
    entries(providers.customOAuth)
    return result
  }, [providers])

  const totalCreds = useMemo(() => {
    // TODO: re-enable when we support UUIDs for Databricks and Snowflake
    return [/*providers.databricks, providers.snowflake, */ providers.customOAuth].reduce((acc, provider) => {
      return acc + provider.credentials.length
    }, 0)
  }, [providers])

  const numberSignedIn = signedInCreds.length

  const providerLogo = (providerName: string) => {
    switch (providerName) {
      case providers.databricks.providerName:
        return <DatabricksLogo />
      case providers.snowflake.providerName:
        return <SnowflakeLogo />
      case providers.customOAuth.providerName:
        return <KeyRoundIcon />
    }
  }

  return (
    <Tooltip>
      <div className={cn(className, "space-y-2")}>
        <Collapsible open={open && numberSignedIn > 0} onOpenChange={setOpen}>
          <div className="flex items-center gap-2">
            <Label className="text-sm font-medium">
              Custom OAuth Credentials ({numberSignedIn.toString(10)}/{totalCreds.toString(10)})
            </Label>
            <TooltipTrigger>
              <InfoIcon className="size-4" />
            </TooltipTrigger>
            <div className="flex-1" />
            <CollapsibleTrigger disabled={!signedInCreds.length} className="disabled:opacity-30">
              {open && numberSignedIn > 0 ? <ChevronUpIcon /> : <ChevronDownIcon />}
            </CollapsibleTrigger>
          </div>
          <CollapsibleContent variant="animated">
            <Separator className="my-2" />
            {signedInCreds.map(([providerName, uid, name]) => (
              <div key={uid} className="flex gap-2">
                {providerLogo(providerName)}
                <div>{name}</div>
              </div>
            ))}
          </CollapsibleContent>
        </Collapsible>
      </div>
      <TooltipContent className="max-w-md">
        <div className="text-wrap">
          These are credentials that you have authenticated with. The Workbench API can access these providers when
          invoked manually from the console or programmatically in code.
        </div>
      </TooltipContent>
    </Tooltip>
  )
}
