import { useEffect, useState } from "react"
import { KeyRoundIcon } from "lucide-react"
import { OAuthControl } from "./oauth_control"
import { ProviderSection } from "./provider_section"
import { CustomOAuth, type CustomOAuthIntegration } from "./custom_oauth.ts"
import { prettifyName } from "@/lib/formatter"

export interface CustomOAuthProvidersProps {
  customOAuth: CustomOAuth
  className?: string
  canUse?: boolean
}

export function CustomOAuthProviders({ customOAuth, className, ...props }: CustomOAuthProvidersProps) {
  const [providers, setProviders] = useState(
    customOAuth.credentials.filter((provider) => (props.canUse ? customOAuth.canUse(provider.client_id) : true))
  )
  const [error, setError] = useState(customOAuth.apiError?.message)

  useEffect(() => {
    const onError = (error: string, credential?: string) => {
      if (credential) {
        return
      }
      setError(error)
    }

    const onCredentials = (providers: CustomOAuthIntegration[]) => {
      setProviders(providers.filter((provider) => (props.canUse ? customOAuth.canUse(provider.client_id) : true)))
    }

    setError(customOAuth.apiError?.message)

    customOAuth.on("credentials", onCredentials)
    customOAuth.on("error", onError)

    return () => {
      customOAuth.off("credentials", onCredentials)
      customOAuth.off("error", onError)
    }
  }, [customOAuth, props.canUse])

  return (
    <ProviderSection
      title={customOAuth.providerName ?? "Custom OAuth"}
      logo={<KeyRoundIcon />}
      id="rstudio_group_custom_oauth"
      disabled={!providers.length}
      error={error}
      clearError={() => setError("")}
    >
      <div>
        {providers.length ? (
          providers.map((provider) => (
            <OAuthControl
              key={provider.client_id}
              title={prettifyName(provider.display_name ?? provider.name ?? provider.client_id)}
              credentialId={provider.client_id}
              provider={customOAuth}
              details={provider}
            />
          ))
        ) : (
          <div>No Custom OAuth integrations configured</div>
        )}
      </div>
    </ProviderSection>
  )
}
