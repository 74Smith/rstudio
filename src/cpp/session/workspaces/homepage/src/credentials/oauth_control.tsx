import { useEffect, useState } from "react"
import { LogInIcon, LogOutIcon, XIcon } from "lucide-react"
import { Credential, canAuthenticate } from "./credential"
import { OAuthDetailsDialog } from "./oauth_details_dialog"
import { Errors } from "@/components/errors"

import { Button } from "@/components/ui/button"
import { cn } from "@/lib/utils"
import type { ZodOAuthIntegration } from "@/lib/api/schemas"

export interface OAuthControlProps<T> {
  title: string
  provider: Credential<T>
  credentialId: string
  details?: ZodOAuthIntegration
}

export function OAuthControl<T>({ title, provider, credentialId, details }: OAuthControlProps<T>) {
  const [pending, setPending] = useState(provider.pending(credentialId))
  const [error, setError] = useState(details?.error?.message)
  const [canAuth, setCanAuth] = useState(provider.canAuthenticate(credentialId))
  const [authenticated, setAuthenticated] = useState(false)

  useEffect(() => {
    const updateAuthenticated = () => {
      const [, cred] = provider.getCredential(credentialId)
      if (!cred || !canAuthenticate(cred)) {
        setAuthenticated(false)
        return
      }
      setAuthenticated(cred.authenticated)
    }

    const onSignInEvent = () => {
      setPending(provider.pending(credentialId))
      setCanAuth(provider.canAuthenticate(credentialId))
      updateAuthenticated()
    }

    const onError = (error: string, credential?: string) => {
      if (!credential) {
        return
      }
      if (credential !== credentialId) {
        return
      }
      setError(error)
    }

    if (details?.error?.message) {
      setError(details.error.message)
    }

    setPending(provider.pending(credentialId))
    updateAuthenticated()

    provider.on("start-sign-in", onSignInEvent)
    provider.on("end-sign-in", onSignInEvent)
    provider.on("error", onError)
    provider.on("credentials", onSignInEvent)

    return () => {
      provider.off("start-sign-in", onSignInEvent)
      provider.off("end-sign-in", onSignInEvent)
      provider.off("error", onError)
      provider.off("credentials", onSignInEvent)
    }
  }, [provider, credentialId, details])

  const onClick = () => {
    if (details?.error) {
      return
    }
    if (pending) {
      return
    }

    setError("")

    if (authenticated) {
      provider.signOut(credentialId)
      return
    }

    provider.signIn(credentialId)
  }

  const onCancel = () => {
    setError("")
    provider.cancelSignIn(credentialId)
  }

  const id = `${provider.providerName?.toLowerCase() ?? "credential"}-${credentialId}`
  const buttonText = authenticated ? "Sign Out" : error ? "Retry" : pending ? "Signing In..." : "Sign In"
  const buttonActionPrefix = authenticated
    ? "Sign out from"
    : error
      ? "Retry sign in for"
      : pending
        ? "Signing in to"
        : "Sign in to"

  return (
    <div className="group/main my-1 flex flex-wrap" id={id}>
      <div
        className="group/title flex flex-1 cursor-pointer items-center rounded-sm first:mt-0 last:mb-0 hover:bg-input/50"
        id={id}
      >
        <div className={cn("flex-1 pl-2 leading-9", authenticated && "border-l-2 border-l-primary")} onClick={onClick}>
          {title}
        </div>
        {(canAuth || authenticated) && !details?.error && (
          <>
            <Button
              data-action={authenticated ? "sign-out" : "sign-in"}
              variant={authenticated ? "default" : "outline"}
              className={cn("relative w-12 group-hover/title:w-26 hover:w-26", pending && "w-26")}
              disabled={pending}
              style={{ pointerEvents: undefined }}
              onClick={onClick}
              title={`${buttonActionPrefix} ${title}`}
              aria-label={`${buttonActionPrefix} ${title}`}
            >
              <div
                className={cn(
                  "opacity-100 transition-all duration-100 group-hover/title:opacity-0",
                  pending && "opacity-0"
                )}
              >
                {authenticated ? <LogOutIcon /> : <LogInIcon />}
              </div>
              <div
                className={cn(
                  "absolute inset-0 flex items-center justify-center opacity-0 transition-all duration-100 group-hover/title:opacity-100",
                  pending && "opacity-100"
                )}
              >
                {buttonText}
              </div>
            </Button>
            {pending && (
              <Button
                title="Cancel sign-in"
                aria-label="Cancel sign-in"
                variant="ghost"
                data-action="cancel-sign-in"
                className="cursor-pointer text-destructive"
                onClick={onCancel}
              >
                <XIcon />
              </Button>
            )}
          </>
        )}
      </div>
      {details && <OAuthDetailsDialog {...details} className="ml-1 opacity-50 group-hover/main:opacity-100" />}
      {error && (
        <>
          <div className="h-1 basis-full" />
          <Errors error={error} className="flex-1 p-2" />
        </>
      )}
    </div>
  )
}
