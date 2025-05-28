import { useState, useEffect, useCallback } from "react"
import WorkbenchSelection from "./workbench_selection"
import LauncherClient, { fieldName, type Session } from "./launcher_client"
import type { LaunchSpec } from "@/lib/api/launcher_types"
import { Workbenches, type Workbench } from "@/lib/workbenches"
import type { RecentProject } from "@/lib/api/types"
import { LauncherContext } from "./launcher_provider"
import { ClusterList } from "./cluster_list"
import { ClusterOptions } from "./cluster_options"
import { WorkbenchError } from "./workbench_error"

import {
  Dialog,
  DialogClose,
  DialogDescription,
  DialogContent,
  DialogFooter,
  DialogHeader,
  DialogTitle,
  DialogTrigger
} from "@/components/ui/dialog"
import { Button } from "@/components/ui/button"
import { Label } from "@/components/ui/label"
import { Input } from "@/components/ui/input"
import { CheckboxButton } from "@/components/ui/checkbox_button"
import { MessageSquareWarning } from "lucide-react"
import { Tooltip, TooltipProvider, TooltipTrigger, TooltipContent } from "@/components/ui/tooltip"
import type { DialogProps } from "@radix-ui/react-dialog"

export interface LauncherDialogProps extends DialogProps {
  project?: RecentProject
  launcherClient: LauncherClient
  defaultNames?: string[]
  workbenches?: Workbench[]
  workbench?: Workbench
  session?: Session
  trigger?: React.ReactNode
  title?: string
}

export function LauncherDialog({
  project,
  launcherClient,
  workbenches: propWorkbenches,
  workbench: propWorkbench,
  defaultNames,
  session,
  trigger = <Button variant="default">New Session</Button>,
  title = "New Session",
  ...props
}: LauncherDialogProps) {
  const [workbenches, setWorkbenches] = useState<Workbench[]>(propWorkbenches ?? launcherClient.workbenches ?? [])
  const [canStart, setCanStart] = useState(true)

  const [autoJoin, setAutoJoin] = useState(false)
  const [notify, setNotify] = useState(false)

  const [disableNotifications, setDisableNotifications] = useState(
    typeof Notification === "undefined" || Notification.permission === "denied"
  )

  const [workbench, setWorkbench] = useState<Workbench | undefined>(launcherClient.workbench)
  const [spec, setSpec] = useState(session?.launch_parameters ?? { ...launcherClient.spec })

  const [fatal, setFatal] = useState("")

  /*
  const providers = useMemo(
    () => [launcherClient.aws, launcherClient.databricks, launcherClient.snowflake] as Credential[],
    [launcherClient]
  )
  const [showProviders, setShowProviders] = useState(providers.some((provider) => !!provider.credentials.length))
   */

  useEffect(() => {
    if (!propWorkbenches?.length || !workbench) {
      return
    }
    if (!propWorkbenches.includes(workbench)) {
      setWorkbench(propWorkbenches.at(0))
    }
  }, [workbench, propWorkbenches])

  useEffect(() => {
    const onSpecUpdated = (spec: LaunchSpec) => {
      setSpec({ ...spec })
      setFatal("")
    }

    const onInfoUpdated = () => {
      if (!launcherClient.workbenches?.length) {
        return
      }
      setWorkbenches(launcherClient.workbenches)
      setFatal("")
    }

    const onSetWorkbench = (workbench: (typeof Workbenches)[number]) => {
      setWorkbench(workbench)
      setFatal("")
    }

    const onSetProject = () => {
      setWorkbench(undefined)
    }

    const onCanStart = (canStart: boolean) => {
      setCanStart(canStart)
    }

    const onFatal = (err: string) => {
      setFatal(err)
    }

    setSpec(launcherClient.spec)
    setCanStart(launcherClient.canStartSession())

    launcherClient.on("spec-updated", onSpecUpdated)
    launcherClient.on("info-updated", onInfoUpdated)
    launcherClient.on("set-workbench", onSetWorkbench)
    launcherClient.on("set-project", onSetProject)
    launcherClient.on("can-start", onCanStart)
    launcherClient.on("fatal", onFatal)

    return () => {
      launcherClient.off("spec-updated", onSpecUpdated)
      launcherClient.off("info-updated", onInfoUpdated)
      launcherClient.off("set-workbench", onSetWorkbench)
      launcherClient.off("set-project", onSetProject)
      launcherClient.off("can-start", onCanStart)
      launcherClient.off("fatal", onFatal)
    }
  }, [launcherClient])

  /*
  useEffect(() => {
    const onCredentials = () => {
      setShowProviders(providers.some((provider) => !!provider.credentials.length))
    }

    for (const provider of providers) {
      provider.on("credentials", onCredentials)
    }

    return () => {
      for (const provider of providers) {
        provider.off("credentials", onCredentials)
      }
    }
  }, [launcherClient, providers])

  useEffect(() => {
    const onSetAutoJoin = (autoJoin: boolean) => {
      setAutoJoin(autoJoin)
    }

    const onSetNotify = (notify: boolean) => {
      setNotify(notify)
    }

    setAutoJoin(remote.getAutoJoin())
    setNotify(remote.getNotifyByDefault())

    remote.on("set-auto-join", onSetAutoJoin)
    remote.on("set-notify", onSetNotify)
    return () => {
      remote.off("set-auto-join", onSetAutoJoin)
      remote.off("set-notify", onSetNotify)
    }
  }, [remote])
   */

  useEffect(() => {
    launcherClient.init({
      project,
      workbench: propWorkbench,
      workbenches: propWorkbenches,
      defaultNames,
      session
    })
  }, [defaultNames, launcherClient, project, propWorkbenches, propWorkbench, session])

  const onSelectActiveWorkbench = (workbench: Workbench) => {
    launcherClient.setWorkbench(workbench)
  }

  const onSetNotify = useCallback(
    async (value: boolean, permission?: string) => {
      if (typeof Notification === "undefined") {
        return
      }

      permission ??= Notification.permission

      if (value && permission === "denied") {
        if (notify) {
          // This might occur when permission is granted but later revoked.
          setNotify(false)
        }
        setDisableNotifications(true)
        return
      }

      if (permission === "granted") {
        setNotify(value)
        return
      }

      const result = await Notification.requestPermission()

      // user has closed the request dialog
      if (value && result === "default") {
        return
      }

      onSetNotify(value, result)
    },
    [notify]
  )

  return (
    <Dialog modal {...props}>
      <DialogTrigger asChild>{trigger}</DialogTrigger>
      <DialogContent className="sm:max-w-[calc(100%-2rem)] lg:max-w-[94ch]">
        <DialogHeader>
          <DialogTitle>{title}</DialogTitle>
          <DialogDescription>Create or resume a session</DialogDescription>
        </DialogHeader>
        <LauncherContext.Provider value={launcherClient}>
          <div className="flex flex-col items-stretch gap-3">
            <WorkbenchSelection
              onSelectActiveWorkbench={onSelectActiveWorkbench}
              workbenches={workbenches}
              activeWorkbench={workbench}
            />
            <WorkbenchError>
              {workbench && (
                <>
                  <div>
                    <Label htmlFor="rstudio_label_session_name">Session Name</Label>
                    <Input
                      id="rstudio_label_session_name"
                      value={spec.name}
                      onChange={(evt) => {
                        launcherClient.setName(evt.currentTarget.value)
                      }}
                    />
                  </div>
                  {/*showProviders && [VSCode, RStudio, Positron].includes(workbench) && (
                    <fieldset style={{ position: "relative" }} id="rstudio_label_session_credentials">
                      <legend className="options">Session Credentials</legend>
                      <EditCredentialsButton
                        style={{ position: "absolute", top: "-0.33rem", right: 0 }}
                        className="btn btn-default"
                        launcherClient={launcherClient}
                      />
                      <CredentialSelection launcherClient={launcherClient} style={{ marginTop: "0.5rem" }} />
                    </fieldset>
                    )*/}
                  <ClusterList />
                  <ClusterOptions clusterName={spec.cluster} />
                  {fatal && (
                    <div id="launcher-fatal-configuration" className="text-red-600">
                      {fatal}
                    </div>
                  )}
                </>
              )}
            </WorkbenchError>
          </div>
        </LauncherContext.Provider>
        <DialogFooter>
          <CheckboxButton
            checked={autoJoin}
            disabled={!canStart}
            id="modal-auto-join-button"
            onClick={() => {
              setAutoJoin(!autoJoin)
            }}
            onCheckedChange={setAutoJoin}
          >
            Join session when ready
          </CheckboxButton>
          {!disableNotifications && (
            <CheckboxButton
              checked={notify}
              disabled={!canStart}
              id="modal-notification-button"
              onClick={() => {
                onSetNotify(!notify)
              }}
              onCheckedChange={(checked) => {
                onSetNotify(checked)
              }}
            >
              Send notification when ready
            </CheckboxButton>
          )}
          <div className="flex-1" />
          <DialogClose asChild>
            <Button variant="secondary">Cancel</Button>
          </DialogClose>
          <Button
            variant="default"
            disabled={!canStart}
            onClick={() => {
              launcherClient.launchSession()
            }}
          >
            Launch
          </Button>
          {!canStart && (
            <TooltipProvider>
              <Tooltip>
                <TooltipTrigger asChild>
                  <Button variant="outline" className="pointer-events-auto size-9 rounded-full">
                    <MessageSquareWarning className="text-red-500" />
                  </Button>
                </TooltipTrigger>
                <TooltipContent>
                  <div className="font-bold">Session cannot start due to invalid settings:</div>
                  {launcherClient.validateLaunchSpec().map(([source, error], index) => (
                    <div key={index}>
                      <strong>{fieldName(source)}: </strong>
                      <span>{error}</span>
                    </div>
                  ))}
                </TooltipContent>
              </Tooltip>
            </TooltipProvider>
          )}
        </DialogFooter>
      </DialogContent>
    </Dialog>
  )
}
