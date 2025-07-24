import { StateError } from "../state_error"
import { StateLoading } from "../state_loading"
import { Card } from "../ui/card"
import { AuditedJobDetailsView } from "./audited_job_details"
import { ConsoleOutput } from "./console_output"
import { JobDetails } from "./job_details"
import { JobResourceReadout } from "./job_resource_readout"
import { getAuditedJobId, isJobAudited, isJobTerminal } from "@/lib/utils/jobs"
import { useJobs } from "@/lib/api/use_jobs"
import { useJobInfo, useStreamingJobOutput, useStreamingJobResources } from "@/lib/api/queries"

export interface JobDetailsPageProps {
  jobId: string
}

export function JobDetailsPage({ jobId }: JobDetailsPageProps) {
  // use the model job because it has the optimistically mutated status from the global stream
  // plus we have to determine whether the job is audited or not based on the ID
  const { data: jobs } = useJobs()
  const job = jobs?.find((j) => getAuditedJobId(j) === jobId || jobId === j.id)
  const audited = (job && isJobAudited(job)) ?? false

  const { data: jobInfo, isPending, isError, refetch } = useJobInfo(job)

  // if the job is in the model and this is an audited job, use the modelJob status
  // because it has the optimistically mutated status
  // otherwise, fallback to the jobInfo status
  const isAuditedComplete =
    //---------- undefined | true/false ---------- ?? ------------- undefined | true/false --------------
    audited && ((job && isJobTerminal(job.status)) ?? (jobInfo?.status && isJobTerminal(jobInfo.status)))

  const {
    data: outputEntries,
    isPending: outputPending,
    isError: outputError,
    isFetching: outputFetching
  } = useStreamingJobOutput(job)

  const { data: resources, isPending: resourcesPending, isError: resourcesError } = useStreamingJobResources(job)

  if (isPending) {
    return <StateLoading />
  }

  if (isError) {
    return <StateError description="Error loading job details." refetch={refetch} />
  }

  return (
    <div className="space-y-6">
      <Card className="relative p-4 text-sm lg:text-base">
        <JobDetails job={{ ...jobInfo, ...(job && { status: job.status }) }} showDetailsButton={false} />
      </Card>
      {isAuditedComplete && <AuditedJobDetailsView jobId={jobId} className="mt-4" />}
      <Card className="p-4 text-sm lg:text-base">
        <h2 className="text-xl">{`${job && !isJobTerminal(job.status) ? "Resource Usage and " : ""}Job Output`}</h2>
        {job && !isJobTerminal(job.status) && (
          <JobResourceReadout pending={resourcesPending} error={resourcesError} {...resources?.at(-1)} />
        )}
        <ConsoleOutput entries={outputEntries} pending={outputPending} error={outputError} fetching={outputFetching} />
      </Card>
    </div>
  )
}
