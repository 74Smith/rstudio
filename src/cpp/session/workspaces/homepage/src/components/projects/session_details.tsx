import { useEffect } from "react"
import { JobDetailsList } from "../jobs/job_details"
import { StateError } from "../state_error"
import { StateLoading } from "../state_loading"
import { StatusIndicator } from "../status_indicator"
import { Button } from "../ui/button"
import {
  Dialog,
  DialogClose,
  DialogContent,
  DialogDescription,
  DialogFooter,
  DialogHeader,
  DialogTitle,
  DialogTrigger
} from "../ui/dialog"
import { Tabs, TabsContent, TabsList, TabsTrigger } from "../ui/tabs"
import { formatSize } from "@/lib/utils"
import { mapSessionToStatus } from "@/lib/status"
import { formatDate } from "@/lib/date_fns"
import { type ZodSession } from "@/lib/api/schemas"
import { useJobInfoList, usePollingModel } from "@/lib/api/queries"
import { useKillSession } from "@/lib/api/mutations"
import { useExpirationData } from "@/lib/api/expiration_store"

export interface SessionDetailsProps {
  session: ZodSession
}

export function SessionDetails({ session }: SessionDetailsProps) {
  const status = mapSessionToStatus(session)
  // TODO: need to get session expiration data

  const { mutate: forceQuitSession, isPending } = useKillSession()
  const expiration = useExpirationData(session.id)

  const labelClass = "text-foreground/80"
  const rowClass = "grid col-span-full grid-cols-subgrid gap-x-6"

  return (
    <>
      <h2 className="mb-2 text-xl">{session.display_name || session.label}</h2>
      <div className="grid grid-cols-[max-content_1fr] gap-x-6 gap-y-3">
        <div className={rowClass} tabIndex={0}>
          <div className={labelClass}>Working directory</div>
          <div>{session.working_dir}</div>
        </div>

        {session.r_version && (
          <div className={rowClass} tabIndex={0}>
            <div className={labelClass}>R Version</div>
            <div>
              R {session.r_version}
              {session.r_version_label && "(" + session.r_version_label + ")"}
            </div>
          </div>
        )}

        <div className={rowClass} tabIndex={0}>
          <div className={labelClass}>Status</div>
          <div>
            <StatusIndicator title={status.title} color={status.color} />
          </div>
        </div>

        {!session.running && !session.executing && !!session.suspend_size && (
          <div className={rowClass} tabIndex={0}>
            <div className={labelClass}>Suspended Size</div>
            <div>{formatSize(session.suspend_size)}</div>
          </div>
        )}

        {session.launch_parameters?.aws_role && (
          <div className={rowClass} tabIndex={0}>
            <div className={labelClass}>AWS Role</div>
            <div>{session.launch_parameters.aws_role}</div>
          </div>
        )}

        {session.launch_parameters?.databricks_instance && (
          <div className={rowClass} tabIndex={0}>
            <div className={labelClass}>Databricks Instance</div>
            <div>{session.launch_parameters.databricks_instance}</div>
          </div>
        )}

        {session.launch_parameters?.snowflake_role && (
          <div className={rowClass} tabIndex={0}>
            <div className={labelClass}>Snowflake Role</div>
            <div>{session.launch_parameters.snowflake_role}</div>
          </div>
        )}

        <div className={rowClass} tabIndex={0}>
          <div className={labelClass}>Created</div>
          <div>{formatDate(session.created)}</div>
        </div>

        {session.last_used && (
          <div className={rowClass} tabIndex={0}>
            <div className={labelClass}>Last used</div>
            <div>{formatDate(session.last_used)}</div>
          </div>
        )}

        {!!expiration?.expirationTime && (
          <div className={rowClass} tabIndex={0}>
            <div className={labelClass}>Expires</div>
            <div>{formatDate(expiration.expirationTime)}</div>
          </div>
        )}
      </div>
      <Dialog>
        <DialogTrigger asChild>
          <Button variant="secondary" disabled={isPending} className="mt-4">
            Force quit
          </Button>
        </DialogTrigger>
        <DialogContent>
          <DialogHeader>
            <DialogTitle className="text-lg">
              <strong>Force Quit</strong>
            </DialogTitle>
            <DialogDescription>Forcefully quit an unresponsive session</DialogDescription>
          </DialogHeader>
          This operation is destructive and may result in an unpredictable state. Use with caution.
          <DialogFooter>
            <DialogClose asChild>
              <Button>Cancel</Button>
            </DialogClose>
            <Button variant="secondary" onClick={() => forceQuitSession(session)}>
              Force Quit
            </Button>
          </DialogFooter>
        </DialogContent>
      </Dialog>
    </>
  )
}

export function SessionDetailsDialog({
  sessionId,
  open = false,
  onOpenChange = undefined,
  ...props
}: {
  sessionId: string
  open?: boolean
  onOpenChange?: (open: boolean) => void
}) {
  const { data: model } = usePollingModel()

  // the query behind jobInfoList "get_jobs" is disabled, which means it won't run automatically
  //
  // this is to prevent loading in all the job information for every session in the list when this
  // dialog mounts its trigger component
  //
  // we only refetch job info when the dialog is opened so that we have fresh job information, and
  // only for the session that is being viewed
  const { data: jobInfoList, refetch, isPending: jobsPending, isError: jobsError } = useJobInfoList([sessionId])
  useEffect(() => {
    if (open) {
      refetch()
    }
  }, [open, refetch])

  const session = model?.sessions.find((s) => s.id === sessionId)
  if (!session) {
    return <div>Session not found</div>
  }

  return (
    <Dialog open={open} onOpenChange={onOpenChange} {...props}>
      <DialogContent className="sm:max-w-[calc(100%-2rem)] lg:max-w-[94ch]">
        <DialogHeader>
          <DialogTitle>Session Details</DialogTitle>
          <DialogDescription>View session info and launcher diagnostics</DialogDescription>
        </DialogHeader>
        <Tabs value="jobs">
          <TabsList className="w-full">
            <TabsTrigger value="session">Session</TabsTrigger>
            <TabsTrigger value="jobs">Launcher Diagnostics</TabsTrigger>
          </TabsList>
          <TabsContent value="session">
            <SessionDetails session={session} />
          </TabsContent>
          <TabsContent value="jobs">
            {jobsPending ? (
              <StateLoading />
            ) : jobsError ? (
              <StateError description="There was an error loading the jobs." />
            ) : jobInfoList.length === 0 ? (
              <StateError title={false} description="No jobs found." />
            ) : (
              <JobDetailsList jobs={jobInfoList} className="max-h-[calc(100vh-18rem)] overflow-auto" />
            )}
          </TabsContent>
        </Tabs>
      </DialogContent>
    </Dialog>
  )
}
