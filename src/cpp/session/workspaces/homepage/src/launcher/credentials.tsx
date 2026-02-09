import { Link } from "@tanstack/react-router"
import { InfoIcon, SettingsIcon } from "lucide-react"
import { useEffect, useMemo, useState } from "react"
import { Card, CardAction, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import { CredentialSelection } from "@/credentials/credential_selection"
import type { Credentials } from "@/credentials/credentials_context"
import { AvailableCredentials } from "@/credentials/available_credentials"
import { Label } from "@/components/ui/label"
import type { Credential } from "@/credentials/credential"
import { Positron, RStudio, VSCode, workbenchName, type Workbench } from "@/lib/workbenches"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "@/components/ui/tooltip"
import { cn } from "@/lib/utils"

function hasAdvancedCredentials(credentials: Credentials) {
  return Object.values(credentials)
    .filter((provider: Credential) => provider.providerName !== credentials.customOAuth.providerName)
    .some((provider: Credential) => !!provider.credentials.length)
}

export function Credentials({ workbench, credentials }: { workbench: Workbench; credentials: Credentials }) {
  const [hasAdvanced, setHasAdvanced] = useState(hasAdvancedCredentials(credentials))

  const showAdvanced = useMemo(
    () => [RStudio, VSCode, Positron].includes(workbench) && hasAdvanced,
    [workbench, hasAdvanced]
  )

  const [showCustomOAuth, setShowCustomOAuth] = useState(credentials.customOAuth.credentials.length > 0)

  useEffect(() => {
    const onCredentials = () => {
      setHasAdvanced(hasAdvancedCredentials(credentials))
      setShowCustomOAuth(credentials.customOAuth.credentials.length > 0)
    }

    for (const provider of Object.values(credentials)) {
      ;(provider as Credential).on("credentials", onCredentials)
    }

    return () => {
      for (const provider of Object.values(credentials)) {
        ;(provider as Credential).off("credentials", onCredentials)
      }
    }
  }, [credentials])

  if (!showAdvanced && !showCustomOAuth) {
    return null
  }

  const userGuideLink =
    "https://docs.posit.co/ide/server-pro/user/posit-workbench/managed-credentials/managed-credentials.html"

  return (
    <Card className="gap-4 py-4">
      <CardHeader className="px-4">
        <CardTitle>
          <span className="flex-1">Session Credentials</span>
        </CardTitle>
        <CardAction>
          <Link
            to="/settings/credentials"
            title="Managed credentials settings"
            aria-label="Managed credentials settings"
          >
            <SettingsIcon />
          </Link>
        </CardAction>
      </CardHeader>
      <CardContent className="px-4">
        <TooltipProvider>
          {showAdvanced && (
            <Tooltip>
              <div className="mb-1 flex items-center gap-2">
                <Label className="text-sm font-medium">Advanced Integrations</Label>
                <TooltipTrigger>
                  <InfoIcon className="size-4" />
                </TooltipTrigger>
              </div>
              <CredentialSelection {...credentials} />
              <TooltipContent className="max-w-md">
                <div className="text-wrap">
                  These integrations allow {workbenchName(Positron)}, {workbenchName(RStudio)}, and{" "}
                  {workbenchName(VSCode)} sessions to natively utilize extensions, CLI tools, SDKs, database drivers,
                  and more. See the{" "}
                  <a className="text-blue-200 underline" href={userGuideLink} target="_blank" rel="noreferrer">
                    User Guide
                  </a>{" "}
                  for more information.
                </div>
              </TooltipContent>
            </Tooltip>
          )}
          {showCustomOAuth && <AvailableCredentials className={cn(showAdvanced && "mt-2")} />}
        </TooltipProvider>
      </CardContent>
    </Card>
  )
}
