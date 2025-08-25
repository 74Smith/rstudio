import { useEffect, useRef, useState } from "react"
import { useRouter } from "@tanstack/react-router"
import { Button } from "../ui/button"
import { Dialog, DialogContent, DialogDescription, DialogHeader, DialogTitle } from "../ui/dialog"
import { JobDetailsList } from "../jobs/job_details"
import { ToastComponent } from "./toast_component"
import { useJobInfoListIds } from "@/lib/api/queries"
import { useSettingsStore } from "@/lib/settings"
import { pluralize } from "@/lib/utils/pluralize"

export interface AbnormalExitsToastProps {
  id: string | number
  jobIds: string[]
}

export function AbnormalExitsToast({ id, jobIds: jobIdsProp }: AbnormalExitsToastProps) {
  const [open, setOpen] = useState(false)
  const [jobIds, setJobIds] = useState<Set<string>>(new Set())
  const { data: jobInfoList, refetch, isPending: jobsPending, isError: jobsError } = useJobInfoListIds(jobIdsProp)

  const jobIdsRef = useRef(jobIds)

  // Keep a ref of jobIds to avoid triggering the useEffect on changes
  useEffect(() => {
    jobIdsRef.current = jobIds
  }, [jobIds])

  // Fetch the abnormal exit jobs when the job IDs change
  useEffect(() => {
    const newIds = new Set(jobIdsProp)
    // only update if the open state is true and the job IDs have changed
    if (open && newIds.symmetricDifference(jobIdsRef.current).size > 0) {
      setJobIds(newIds)
      refetch()
    }
  }, [open, jobIdsProp, refetch])

  // Close the dialog when the router resolves
  const router = useRouter()
  useEffect(() => {
    return router.subscribe("onResolved", () => setOpen(false))
  }, [router])

  const setAbnormalExitsLastChecked = useSettingsStore((state) => state.setAbnormalExitsLastChecked)

  return (
    <Dialog open={open} onOpenChange={setOpen}>
      <ToastComponent
        id={id}
        title="Abnormal exits"
        description={
          <span className="inline-block">
            {jobIdsProp.length} Abnormal {pluralize(jobIdsProp.length, "exit", "exits")} found
          </span>
        }
        actions={
          <Button className="mr-2" onClick={() => setOpen(true)}>
            Details
          </Button>
        }
        button={{
          label: "Dismiss",
          onClick: () => {
            setOpen(false)
            setAbnormalExitsLastChecked()
          }
        }}
      />
      <DialogContent className="sm:max-w-[calc(100%-2rem)] lg:max-w-[94ch]">
        <DialogHeader>
          <DialogTitle>Abnormal exits</DialogTitle>
          <DialogDescription>Jobs that have exited abnormally</DialogDescription>
        </DialogHeader>
        {jobsPending ? (
          <div>Loading jobs...</div>
        ) : jobsError ? (
          <div>Error loading jobs</div>
        ) : (
          <JobDetailsList jobs={jobInfoList} className="max-h-[calc(100vh-18rem)] overflow-auto" />
        )}
      </DialogContent>
    </Dialog>
  )
}
