import { useContext, useEffect, useRef, useState } from "react"
import type { DialogProps } from "@radix-ui/react-dialog"
import { Link } from "@tanstack/react-router"
import { MessageSquareWarningIcon, SettingsIcon } from "lucide-react"
import { useShallow } from "zustand/shallow"
import { useQueryClient } from "@tanstack/react-query"
import { ClusterList } from "./cluster_list"
import { ClusterOptions } from "./cluster_options"
import LauncherClient, { fieldName } from "./launcher_client"
import { LauncherProvider } from "./launcher_provider"
import { WorkbenchError } from "./workbench_error"
import WorkbenchSelection from "./workbench_selection"
import { useLauncherStore } from "./launcher_store"
import { LauncherStoreContext } from "./launcher_store_provider"
import type { Credential } from "@/credentials/credential"
import type { InfoResult, LaunchSpec } from "@/lib/api/launcher_types"
import { Positron, RStudio, VSCode, type Workbench } from "@/lib/workbenches"

import { AutoJoin, SessionNotify } from "@/components/settings/session_settings"
import { autoJoinToast, toast } from "@/components/toasts/toast"
import { Button } from "@/components/ui/button"
import {
  Dialog,
  DialogClose,
  DialogContent,
  DialogDescription,
  DialogFooter,
  DialogHeader,
  DialogTitle,
  DialogTrigger
} from "@/components/ui/dialog"
import { Input } from "@/components/ui/input"
import { Label } from "@/components/ui/label"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "@/components/ui/tooltip"
import { CredentialSelection } from "@/credentials/credential_selection"
import { CredentialsContext } from "@/credentials/credentials_context"
import { useSettingsStore } from "@/lib/settings"
import { usePollingModel } from "@/lib/api/queries"
import { getDefaultNames } from "@/lib/utils/model"
import { log } from "@/lib/logging"

export interface LauncherDialogProps extends DialogProps {
  launcherClient: LauncherClient
  trigger?: React.ReactNode
  title?: string
}

export function LauncherDialog({
  launcherClient,
  trigger = <Button variant="default">New Session</Button>,
  title,
  ...props
}: LauncherDialogProps) {
  const client = useQueryClient()
  const autoJoin = useSettingsStore((state) => state.autoJoin)
  const sessionNotify = useSettingsStore((state) => state.sessionNotify)
  const setNotifyForSessions = useSettingsStore((state) => state.setNotifyForSessions)
  const markSessionFresh = useSettingsStore((state) => state.markSessionFresh)

  const { data: model } = usePollingModel()

  const { workbenches, availableWorkbenches, workbench, project, session, setWorkbench, setAvailableWorkbenches } =
    useLauncherStore(
      useShallow((state) => ({
        workbenches: state.workbenches,
        availableWorkbenches: state.availableWorkbenches,
        workbench: state.workbench,
        project: state.project,
        session: state.session,
        setAvailableWorkbenches: state.setAvailableWorkbenches,
        setWorkbench: state.setWorkbench
      }))
    )

  const [canStart, setCanStart] = useState(true)

  const [spec, setSpec] = useState(session?.launch_parameters ?? { ...launcherClient.spec })

  const [fatal, setFatal] = useState("")

  const credentials = useContext(CredentialsContext)
  const [showProviders, setShowProviders] = useState(
    Object.values(credentials).some((provider: Credential) => !!provider.credentials.length)
  )

  const { setLauncherOpen, open: launcherOpen } = useLauncherStore((state) => state)

  useEffect(() => {
    const onSpecUpdated = (spec: LaunchSpec) => {
      setSpec({ ...spec })
      setFatal("")
    }

    const onInfoUpdated = (info: InfoResult) => {
      const availableWorkbenches = new Set(Object.keys(info.workbenches) as Workbench[])
      if (!availableWorkbenches.size) {
        return
      }
      setAvailableWorkbenches(availableWorkbenches)
      setFatal("")
    }

    const onSetWorkbench = (workbench: Workbench) => {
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
  }, [launcherClient, setWorkbench, setAvailableWorkbenches])

  useEffect(() => {
    const onCredentials = () => {
      setShowProviders(Object.values(credentials).some((provider: Credential) => !!provider.credentials.length))
    }

    for (const provider of Object.values(credentials)) {
      ;(provider as Credential).on("credentials", onCredentials)
    }

    return () => {
      for (const provider of Object.values(credentials)) {
        ;(provider as Credential).off("credentials", onCredentials)
      }
    }
  }, [launcherClient, credentials])

  const launcherStore = useContext(LauncherStoreContext)

  useEffect(() => {
    launcherClient.init({
      store: launcherStore,
      project,
      workbench,
      workbenches: workbenches.length ? workbenches : Array.from(availableWorkbenches),
      session
    })
  }, [launcherClient, project, workbenches, availableWorkbenches, workbench, session, launcherStore])

  useEffect(() => {
    if (model && launcherOpen) {
      const defaultNames = getDefaultNames(model)
      launcherClient.updateDefaultNames(defaultNames)
    }
  }, [launcherClient, model, launcherOpen])

  const onSelectActiveWorkbench = (workbench: Workbench) => {
    setWorkbench(workbench)
  }

  const validationErrors = launcherClient.validateLaunchSpec()

  const autoJoinRef = useRef<HTMLElement>(undefined)
  const sessionNotifyRef = useRef<HTMLElement>(undefined)

  return (
    <Dialog modal open={launcherOpen} onOpenChange={setLauncherOpen} {...props}>
      <DialogTrigger asChild>{trigger}</DialogTrigger>
      <DialogContent className="sm:max-w-[calc(100%-2rem)] lg:max-w-[94ch]">
        <DialogHeader>
          <DialogTitle>{title ?? (session ? "Resume Session" : "New Session")}</DialogTitle>
          <DialogDescription>
            {session
              ? "Resume an existing session"
              : `Create a new session${project ? ` in project "${project.name}"` : ""}`}
          </DialogDescription>
        </DialogHeader>
        <LauncherProvider value={launcherClient}>
          <div className="relative flex flex-col items-stretch gap-3" id="launcher-ui">
            <WorkbenchSelection
              onSelectActiveWorkbench={onSelectActiveWorkbench}
              workbenches={workbenches.length ? workbenches : Array.from(availableWorkbenches)}
              activeWorkbench={workbench}
            />
            <WorkbenchError>
              {workbench && (
                <>
                  <div>
                    <Label htmlFor="rstudio_label_session_name" className="mb-2">
                      Session Name
                    </Label>
                    <TooltipProvider>
                      <Tooltip>
                        <TooltipTrigger asChild>
                          <div>
                            <Input
                              id="rstudio_label_session_name"
                              value={spec.name}
                              required
                              aria-describedby="session_name_required_error"
                              aria-invalid={!spec.name.trim()}
                              disabled={!!session}
                              onChange={(evt) => {
                                launcherClient.setName(evt.currentTarget.value)
                              }}
                            />
                          </div>
                        </TooltipTrigger>
                        {!!session && <TooltipContent>Session cannot be renamed while resuming.</TooltipContent>}
                      </Tooltip>
                    </TooltipProvider>
                    {!spec.name.trim() && (
                      <div id="session_name_required_error" className="text-sm text-destructive">
                        A name is required
                      </div>
                    )}
                  </div>
                  {showProviders && [VSCode, RStudio, Positron].includes(workbench) && (
                    <fieldset
                      className="relative mt-4"
                      id="rstudio_label_session_credentials"
                      aria-label="Session credentials selection"
                    >
                      <legend className="mb-2 flex w-full items-center gap-2 text-xl font-thin">
                        <span className="flex-1">Session Credentials</span>
                        <Link to="/settings/credentials" aria-label="Managed credentials settings">
                          <SettingsIcon />
                        </Link>
                      </legend>
                      <CredentialSelection {...credentials} />
                    </fieldset>
                  )}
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
        </LauncherProvider>
        <DialogFooter>
          <Button asChild variant={"outline"} size="lg" className="px-4" onClick={() => autoJoinRef.current?.click()}>
            <div>
              <AutoJoin disabled={!canStart} comp="checkbox" ref={autoJoinRef} />
              <span className="hidden md:block">Auto-join session</span>
              <span className="md:hidden">Auto-join</span>
            </div>
          </Button>

          <Button
            asChild
            variant={"outline"}
            size="lg"
            className="px-4"
            onClick={() => sessionNotifyRef.current?.click()}
          >
            <div>
              <SessionNotify disabled={!canStart} comp="checkbox" ref={sessionNotifyRef} />
              <span className="hidden md:block">Enable notifications</span>
              <span className="md:hidden">Notify me</span>
            </div>
          </Button>

          <div className="flex-1" />
          <DialogClose asChild>
            <Button variant="secondary">Cancel</Button>
          </DialogClose>
          <Button
            variant="default"
            disabled={!canStart}
            onClick={async () => {
              setLauncherOpen(false)
              try {
                const session = await launcherClient.launchSession()
                if (!session) {
                  return
                }

                // shows an indicator that the session is fresh (new / un-joined)
                markSessionFresh(session.id)

                // Show auto-join notification
                if (autoJoin) {
                  autoJoinToast(session.id)
                }

                // add session id to notification list if enabled
                if (sessionNotify) {
                  setNotifyForSessions([session.id])
                }

                await client.invalidateQueries({ queryKey: ["model"] })
              } catch (error) {
                log.error("Failed to launch session: ", error)
                toast({
                  title: "Error launching session",
                  button: {
                    label: "Dismiss"
                  }
                })
              }
            }}
          >
            Launch
          </Button>
          {!canStart && !!validationErrors.length && (
            <TooltipProvider>
              <Tooltip>
                <TooltipTrigger asChild>
                  <Button variant="outline" className="pointer-events-auto size-9 rounded-full">
                    <MessageSquareWarningIcon className="text-red-500" />
                  </Button>
                </TooltipTrigger>
                <TooltipContent>
                  <div className="mb-1 font-bold">Session cannot start due to invalid settings</div>
                  {validationErrors.map(([source, error], index) => (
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
