import { useContext, useEffect, useRef } from "react"
import type { DialogProps } from "@radix-ui/react-dialog"
import { MessageSquareWarningIcon } from "lucide-react"
import { useShallow } from "zustand/shallow"
import { WorkbenchError } from "./workbench_error"
import WorkbenchSelection from "./workbench_selection"
import {
  useCanStartSession,
  useDefaultName,
  useLauncherStore,
  useLaunchSpec,
  useValidateLaunchSpec,
  useWorkbench,
  useWorkbenches
} from "./launcher_store"
import { fieldName } from "./utils"
import { Cluster } from "./cluster"
import { Credentials } from "./credentials"
import { type Workbench } from "@/lib/workbenches"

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
import { CredentialsContext } from "@/credentials/credentials_context"
import { useSettingsStore } from "@/lib/settings"
import { log } from "@/lib/logging"
import type { ZodGetInfoResult } from "@/lib/api/launcher_schemas"
import { usePollingModel } from "@/lib/api/queries"
import { getDefaultNames } from "@/lib/utils/model"
import { useLaunchSession } from "@/lib/api/mutations"
import { Pencil } from "@/components/icons/pencil"

export interface LauncherDialogProps extends DialogProps {
  launcherInfo: ZodGetInfoResult
  trigger?: React.ReactNode
  title?: string
}

export function LauncherDialog({
  launcherInfo,
  trigger = <Button variant="default">New Session</Button>,
  title,
  ...props
}: LauncherDialogProps) {
  const autoJoin = useSettingsStore((state) => state.autoJoin)
  const sessionNotify = useSettingsStore((state) => state.sessionNotify)
  const setNotifyForSessions = useSettingsStore((state) => state.setNotifyForSessions)
  const markSessionFresh = useSettingsStore((state) => state.markSessionFresh)

  const {
    clearUserLaunchSpec,
    project,
    session,

    setLauncherOpen,
    setWorkbench,
    setLastUsedWorkbench,
    setCluster,
    setName,
    setDefaultNames,
    setAwsRole,
    setDatabricksInstance,
    setSnowflakeInfo
  } = useLauncherStore(
    useShallow((state) => ({
      clearUserLaunchSpec: state.clearUserLaunchSpec,

      project: state.project,
      session: state.session,

      setLauncherOpen: state.setLauncherOpen,
      setWorkbench: state.setWorkbench,
      setLastUsedWorkbench: state.setLastUsedWorkbench,
      setCluster: state.setCluster,
      setName: state.setName,
      setDefaultNames: state.setDefaultNames,
      setAwsRole: state.setAwsRole,
      setDatabricksInstance: state.setDatabricksInstance,
      setSnowflakeInfo: state.setSnowflakeInfo
    }))
  )

  const { data: model } = usePollingModel()
  useEffect(() => {
    if (!model) {
      return
    }
    setDefaultNames(getDefaultNames(model))
  }, [model, setDefaultNames])

  const workbenches = useWorkbenches(launcherInfo)
  const workbench = useWorkbench(launcherInfo)

  const spec = useLaunchSpec(launcherInfo, workbench)
  const { name, cluster: clusterName } = spec
  const defaultName = useDefaultName(launcherInfo, workbench)

  const cluster = launcherInfo.clusters.find((cluster) => cluster.name === clusterName)

  const validationErrors = useValidateLaunchSpec(launcherInfo, workbench)
  const canStartSession = useCanStartSession(launcherInfo, workbench)
  const { mutateAsync: launchSession } = useLaunchSession(launcherInfo)

  const credentials = useContext(CredentialsContext)

  const launcherOpen = useLauncherStore((state) => state.open)

  useEffect(() => {
    setAwsRole(credentials.aws.use ? credentials.aws.activeCredential : undefined)
    setDatabricksInstance(credentials.databricks.use ? credentials.databricks.activeCredential : undefined)
    const [, snowflakeRole] = credentials.snowflake.use
      ? credentials.snowflake.getCredential(credentials.snowflake.activeCredential)
      : []
    setSnowflakeInfo(snowflakeRole?.account_id, snowflakeRole?.name)

    const events = [
      credentials.aws.on("set-use-credential", (use) => {
        if (use) {
          setAwsRole(credentials.aws.activeCredential)
        } else {
          setAwsRole()
        }
      }),
      credentials.aws.on("set-active-credential", (credentialName) => {
        if (credentials.aws.use) {
          setAwsRole(credentialName)
        }
      }),
      credentials.databricks.on("set-use-credential", (use) => {
        if (use) {
          setDatabricksInstance(credentials.databricks.activeCredential)
        } else {
          setDatabricksInstance()
        }
      }),
      credentials.aws.on("set-active-credential", (credentialName) => {
        if (credentials.databricks.use) {
          setDatabricksInstance(credentialName)
        }
      }),
      credentials.snowflake.on("set-use-credential", (use) => {
        const [, role] = credentials.snowflake.getCredential(credentials.snowflake.activeCredential)
        if (use && role) {
          setSnowflakeInfo(role.account_id, role.name)
        } else {
          setSnowflakeInfo()
        }
      }),
      credentials.snowflake.on("set-active-credential", (credentialName) => {
        const [, role] = credentials.snowflake.getCredential(credentialName)
        if (credentials.snowflake.use && role) {
          setSnowflakeInfo(role.account_id, role.name)
        } else {
          setSnowflakeInfo()
        }
      })
    ]

    return () => {
      for (const off of events) {
        off()
      }
    }
  }, [credentials, setAwsRole, setDatabricksInstance, setSnowflakeInfo])

  useEffect(() => {
    log.debug(spec)
  }, [spec])

  const onSelectActiveWorkbench = (workbench: Workbench) => {
    // pre-established (this isn't an old bug that's being forcefully preserved) behavior:
    // this should always update the cluster to the default for the workbench
    setWorkbench(workbench)
    const wbDefaultCluster = launcherInfo.workbenches[workbench]?.default_cluster
    if (wbDefaultCluster) {
      log.debug(`Setting default cluster for workbench ${workbench}: ${wbDefaultCluster}`)
      setCluster(wbDefaultCluster)
    }
  }

  const autoJoinRef = useRef<HTMLElement>(undefined)
  const sessionNotifyRef = useRef<HTMLElement>(undefined)

  return (
    <Dialog modal open={launcherOpen} onOpenChange={setLauncherOpen} {...props}>
      <DialogTrigger asChild>{trigger}</DialogTrigger>
      <DialogContent
        className="max-h-[calc(100%-2rem)] overflow-hidden sm:max-w-[calc(100%-2rem)] lg:max-w-[94ch]"
        style={{
          gridTemplateRows: "max-content minmax(4rem, 1fr) max-content"
        }}
      >
        <DialogHeader>
          <DialogTitle>{title ?? (session ? "Resume Session" : "New Session")}</DialogTitle>
          <DialogDescription>
            {session
              ? "Resume an existing session"
              : `Create a new session${project ? ` in project "${project.name}"` : ""}`}
          </DialogDescription>
        </DialogHeader>
        <div className="relative -m-[3px] flex flex-col items-stretch gap-3 overflow-y-auto p-[3px]" id="launcher-ui">
          <WorkbenchSelection
            onSelectActiveWorkbench={onSelectActiveWorkbench}
            workbenches={workbenches}
            activeWorkbench={workbench}
          />
          <WorkbenchError launcherInfo={launcherInfo} workbench={workbench}>
            {workbench && (
              <>
                <div>
                  <Label htmlFor="rstudio_label_session_name" className="mb-2">
                    Session Name
                  </Label>
                  <TooltipProvider>
                    <Tooltip>
                      <TooltipTrigger asChild>
                        <div className="relative">
                          <Input
                            id="rstudio_label_session_name"
                            value={name}
                            required
                            aria-describedby="session_name_required_error"
                            aria-invalid={!name}
                            disabled={!!session}
                            onChange={(evt) => {
                              // don't trim on change to allow spaces at beginning or end while typing
                              setName(evt.currentTarget.value === defaultName ? undefined : evt.currentTarget.value)
                            }}
                            onBlur={(evt) => {
                              const value = evt.currentTarget.value.trim()
                              setName(value == defaultName ? undefined : value)
                            }}
                          />
                          {name !== defaultName && (
                            <Pencil className="pointer-events-none absolute top-1/2 right-1 -translate-y-1/2 opacity-30" />
                          )}
                        </div>
                      </TooltipTrigger>
                      {!!session && <TooltipContent>Session cannot be renamed while resuming.</TooltipContent>}
                    </Tooltip>
                  </TooltipProvider>
                  {!name && (
                    <div id="session_name_required_error" className="text-sm text-destructive">
                      A name is required
                    </div>
                  )}
                </div>
                <Credentials workbench={workbench} credentials={credentials} />
                <Cluster launcherInfo={launcherInfo} workbench={workbench} cluster={cluster} />
              </>
            )}
          </WorkbenchError>
        </div>
        <DialogFooter>
          <Button asChild variant={"outline"} size="lg" className="px-4" onClick={() => autoJoinRef.current?.click()}>
            <div>
              <AutoJoin disabled={!canStartSession} comp="checkbox" ref={autoJoinRef} />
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
              <SessionNotify disabled={!canStartSession} comp="checkbox" ref={sessionNotifyRef} />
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
            disabled={!canStartSession}
            onClick={async () => {
              setLauncherOpen(false)
              try {
                const session = await launchSession()

                if (workbench) {
                  setLastUsedWorkbench(workbench, Date.now())
                }

                // reset the userspec in the launcher store after launching
                clearUserLaunchSpec()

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
          {!canStartSession && !!validationErrors.length && (
            <TooltipProvider>
              <Tooltip>
                <TooltipTrigger asChild>
                  <Button
                    variant="outline"
                    className="pointer-events-auto size-9 rounded-full"
                    aria-label="Show validation error summary"
                  >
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
