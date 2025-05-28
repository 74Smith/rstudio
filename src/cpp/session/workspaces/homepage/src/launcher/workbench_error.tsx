import React, { useContext, useEffect, useMemo, useState } from "react"
import { LauncherContext } from "./launcher_provider"
import { Positron, RStudio, Workbenches } from "@/lib/workbenches"

export function WorkbenchError({ children }: { children?: React.ReactNode }) {
  const launcherClient = useContext(LauncherContext)

  const [workbench, setWorkbench] = useState(launcherClient.workbench)
  const [showLangError, setShowLangError] = useState(false)
  const [showSslError, setShowSslError] = useState(false)

  const lang = useMemo(() => {
    if (!workbench) {
      return ""
    }
    const workbenchInfo = launcherClient.info?.workbenches[workbench]
    if (!workbenchInfo) {
      return ""
    }

    return workbenchInfo.lang?.name
  }, [launcherClient, workbench])

  const showError = useMemo(() => {
    return (showLangError || showSslError) && workbench
  }, [showLangError, showSslError, workbench])

  const url = useMemo(() => {
    if (!lang) {
      return ""
    }

    switch (lang) {
      case "Jupyter":
        return "https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html"
      case "R":
        return "https://docs.posit.co/resources/install-r/"
      case "code-server":
        return "https://docs.posit.co/ide/server-pro/vscode_sessions/installation.html"
      default:
        return "https://docs.posit.co/ide/server-pro"
    }
  }, [lang])

  const sessionName = useMemo(() => {
    if (!workbench) {
      return ""
    }
    let sessionName = workbench
    if ([RStudio, Positron].includes(sessionName)) {
      sessionName += " Pro"
    }
    return sessionName
  }, [workbench])

  useEffect(() => {
    const onSetWorkbench = (workbench: (typeof Workbenches)[number]) => {
      setWorkbench(workbench)
    }

    const onCanStart = (canStart: boolean) => {
      if (canStart) {
        setShowLangError(false)
        setShowSslError(false)
        return
      }

      if (launcherClient.sessionPrereqs.lang) {
        setShowLangError(false)
      } else {
        setShowLangError(true)
      }

      if (launcherClient.sessionPrereqs.allowInsecure) {
        setShowSslError(false)
      } else {
        setShowSslError(true)
      }
    }

    onCanStart(launcherClient.canStartSession())

    launcherClient.on("set-workbench", onSetWorkbench)
    launcherClient.on("can-start", onCanStart)

    return () => {
      launcherClient.off("set-workbench", onSetWorkbench)
      launcherClient.off("can-start", onCanStart)
    }
  }, [launcherClient])

  return !showError ? (
    <>{children}</>
  ) : (
    <div id="launcher-lang-error" className="text-red-600">
      {showLangError && (
        <>
          <p style={{ marginTop: "0.5em" }}>
            {sessionName} Sessions cannot be started because a necessary dependency is not installed: {lang}. Please
            contact your system administrator for assistance.
          </p>
          <p style={{ marginTop: "1em" }}>
            More details about installing {lang} can be found{" "}
            <a href={url} rel="noreferrer" target="_blank">
              here
            </a>
            .
          </p>
        </>
      )}
      {showSslError && (
        <>
          {showLangError && <hr style={{ marginTop: "1em" }} />}
          <p style={{ marginTop: "0.5em" }}>
            {sessionName} Sessions require a secure (SSL-enabled) web environment in order to start and run properly.
          </p>
          <p style={{ marginTop: "1em" }}>
            More details about enabling SSL for Workbench can be found{" "}
            <a
              className="text-blue-600 underline"
              href={"https://docs.posit.co/ide/server-pro/hardening/set_up_ssl.html"}
              rel="noreferrer"
              target="_blank"
            >
              here
            </a>
            .
          </p>
        </>
      )}
    </div>
  )
}
