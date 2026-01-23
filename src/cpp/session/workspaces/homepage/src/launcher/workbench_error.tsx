import React, { useMemo } from "react"
import { workbenchName, type Workbench } from "@/lib/workbenches"
import type { ZodGetInfoResult } from "@/lib/api/launcher_schemas"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"

export function WorkbenchError({
  launcherInfo,
  workbench,
  children
}: {
  launcherInfo: ZodGetInfoResult
  workbench?: Workbench
  children?: React.ReactNode
}) {
  const lang = useMemo(() => {
    if (!workbench) {
      return
    }
    const workbenchInfo = launcherInfo.workbenches[workbench]
    if (!workbenchInfo) {
      return
    }

    return workbenchInfo.lang
  }, [launcherInfo, workbench])

  const langName = lang?.name ?? ""
  const langError = lang ? !lang.available : false

  const sslError = useMemo(() => {
    if (!workbench) {
      return true
    }
    const workbenchInfo = launcherInfo.workbenches[workbench]
    if (!workbenchInfo) {
      return true
    }

    // default is to require secure context
    // so if NOT allow_insecure_context, then return NOT window.isSecureContext
    return !workbenchInfo.allow_insecure_context ? !window.isSecureContext : false
  }, [launcherInfo, workbench])

  const showError = (langError || sslError) && !!workbench

  const url = useMemo(() => {
    if (!langName) {
      return ""
    }

    switch (langName) {
      case "Jupyter":
        return "https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html"
      case "R":
        return "https://docs.posit.co/resources/install-r/"
      case "code-server":
        return "https://docs.posit.co/ide/server-pro/vscode_sessions/installation.html"
      default:
        return "https://docs.posit.co/ide/server-pro"
    }
  }, [langName])

  return !showError ? (
    <>{children}</>
  ) : (
    <Card className="gap-4 py-4" id="launcher-lang-error">
      <CardHeader className="px-4">
        <CardTitle>{workbenchName(workbench)} is unavailable</CardTitle>
      </CardHeader>
      <CardContent className="px-4">
        {langError && (
          <>
            <p>
              {workbenchName(workbench)} Sessions cannot be started because a necessary dependency is not
              installed:&nbsp;
              <span className="rounded-sm bg-input/30 px-2 py-1 font-mono">{langName}</span>. Please contact your system
              administrator for assistance.
            </p>
            <p className="mt-4">
              See more details about installing {langName}:&nbsp;
              <a className="text-posit-blue hover:underline" href={url} rel="noreferrer" target="_blank">
                {url}
              </a>
            </p>
          </>
        )}
        {sslError && (
          <>
            {langError && <hr className="mt-4 mb-2" />}
            <p>
              {workbenchName(workbench)} Sessions require a secure (SSL-enabled) web environment in order to start and
              run properly.
            </p>
            <p className="mt-4">
              See more details about enabling SSL for Workbench:&nbsp;
              <a
                className="text-posit-blue hover:underline"
                href={"https://docs.posit.co/ide/server-pro/hardening/set_up_ssl.html"}
                rel="noreferrer"
                target="_blank"
              >
                https://docs.posit.co/ide/server-pro/hardening/set_up_ssl.html
              </a>
            </p>
          </>
        )}
      </CardContent>
    </Card>
  )
}
