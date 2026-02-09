import { CopyIcon, InfoIcon, KeyRoundIcon } from "lucide-react"
import { useState } from "react"
import React from "react"
import { DatabricksLogo } from "./databricks_control"
import { SnowflakeLogo } from "./snowflake_control"
import type { ZodOAuthIntegration } from "@/lib/api/schemas"
import {
  Dialog,
  DialogContent,
  DialogDescription,
  DialogHeader,
  DialogTitle,
  DialogTrigger
} from "@/components/ui/dialog"
import { Input } from "@/components/ui/input"
import { Label } from "@/components/ui/label"
import { Button } from "@/components/ui/button"
import { toast } from "@/components/toasts/toast"
import { Card, CardContent } from "@/components/ui/card"
import { prettifyName } from "@/lib/formatter"

export function OAuthDetailsDialog({
  uid,
  display_name,
  defaultOpen,
  className,
  ...props
}: ZodOAuthIntegration & { scopes?: string[]; defaultOpen?: boolean; className?: string }) {
  const [open, onOpenChange] = useState(defaultOpen ?? false)

  const labelClass = "text-foreground/80"
  const rowClass = "grid col-span-full grid-cols-subgrid gap-x-6"

  let info: React.ReactNode
  let icon: React.ReactNode
  switch (props.type) {
    case "databricks":
      icon = <DatabricksLogo />
      info = (
        <div className={rowClass}>
          <div className={labelClass}>Workspace URL</div>
          <div>{props.url}</div>
        </div>
      )
      break
    case "snowflake":
      icon = <SnowflakeLogo />
      info = (
        <div className={rowClass}>
          <div className={labelClass}>Account URL</div>
          <div>{new URL(props.auth_url).origin}</div>
        </div>
      )
      break
    case "custom":
      icon = <KeyRoundIcon />
      info = (
        <>
          <div className={rowClass}>
            <div className={labelClass}>Auth URL</div>
            <div>{props.auth_url}</div>
          </div>
          <div className={rowClass}>
            <div className={labelClass}>Token URL</div>
            <div>{props.token_url}</div>
          </div>
        </>
      )
      break
  }

  const inputRef = React.createRef<HTMLInputElement>()

  // force typescript to not complain about this
  // it shouldn't always truthy in the interface -- it's only defined in https -- but it is
  const hasClipboard = (navigator as { clipboard?: Clipboard }).clipboard

  return (
    <Dialog open={open} onOpenChange={onOpenChange}>
      <DialogTrigger asChild>
        <Button
          variant="ghost"
          size="icon"
          className={className}
          aria-label="Show integration details"
          title="Show integration details"
        >
          <InfoIcon />
        </Button>
      </DialogTrigger>
      <DialogContent className="sm:max-w-[calc(100%-2rem)] lg:max-w-[94ch]">
        <DialogHeader>
          <DialogTitle className="flex items-center gap-2 text-2xl">
            {icon} {display_name ?? "Integration"}
          </DialogTitle>
          <DialogDescription>
            {uid ? "ID and details" : "Details"} for this{" "}
            {props.type === "custom" ? "custom" : prettifyName(props.type)} integration
          </DialogDescription>
        </DialogHeader>
        {uid && (
          <>
            <div>
              <Label htmlFor="uid-value" className="mb-2">
                Integration ID
              </Label>
              <div className="relative">
                <Input id="uid-value" ref={inputRef} value={uid} readOnly />
                <Button
                  variant="ghost"
                  size="icon"
                  className="absolute top-0 right-0 bottom-0"
                  aria-label={hasClipboard ? "copy id value to clipboard" : "select id value"}
                  title={hasClipboard ? "copy id value to clipboard" : "select id value"}
                  onClick={async () => {
                    if (hasClipboard) {
                      try {
                        await navigator.clipboard.writeText(uid)
                        toast({
                          title: `${display_name ? `${display_name} ` : ""}Integration`,
                          description: "Copied integration ID to clipboard"
                        })
                      } catch (_err) {
                        toast({
                          title: `${display_name ? `${display_name} ` : ""}Integration`,
                          description: "Could not copy the integration ID to clipboard. You can still copy manually."
                        })
                      }
                      return
                    }
                    if (!inputRef.current) {
                      return
                    }
                    inputRef.current.select()
                  }}
                >
                  <CopyIcon />
                </Button>
              </div>
            </div>
          </>
        )}
        <Card className="relative overflow-hidden p-4 text-sm lg:text-base">
          <CardContent className="grid w-full grid-cols-[max-content_1fr] gap-x-6 gap-y-3 overflow-auto p-0">
            <div className={rowClass}>
              <div className={labelClass}>Client ID</div>
              <div>{props.client_id}</div>
            </div>
            {info}
            {props.scopes && props.scopes.length > 0 && (
              <div className={rowClass}>
                <div className={labelClass}>Scopes</div>
                <div className="pt-[0.2em]">
                  {props.scopes.map((scope) => (
                    <div key={scope} className="mb-1 text-sm">
                      <pre>{scope}</pre>
                    </div>
                  ))}
                </div>
              </div>
            )}
          </CardContent>
        </Card>
      </DialogContent>
    </Dialog>
  )
}
