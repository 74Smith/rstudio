import { useJobInfo, useStreamingJobOutput, useStreamingJobResources } from "@/lib/api/queries"
import { isJobTerminal } from "@/lib/utils/jobs"
import { ConsoleOutput } from "./console_output"
import { JobDetails } from "./job_details"
import { JobResourceReadout } from "./job_resource_readout"

export interface JobDetailsPageProps {
  jobId: string
}

export function JobDetailsPage({ jobId }: JobDetailsPageProps) {
  const { data: job, isPending, isError } = useJobInfo(jobId)

  const {
    data: outputEntries,
    isPending: outputPending,
    isError: outputError,
    isFetching: outputFetching
  } = useStreamingJobOutput(jobId)

  const { data: resources, isPending: resourcesPending, isError: resourcesError } = useStreamingJobResources(job)

  if (isPending) {
    return <div>Loading...</div>
  }

  if (isError) {
    return <div>Error loading job details</div>
  }

  return (
    <div>
      <JobDetails job={job} showDetailsButton={false} />
      {!isJobTerminal(job.status) && (
        <JobResourceReadout className="mt-2" pending={resourcesPending} error={resourcesError} {...resources?.at(-1)} />
      )}
      <ConsoleOutput
        className="mt-2"
        entries={outputEntries}
        pending={outputPending}
        error={outputError}
        fetching={outputFetching}
      />
    </div>
  )
}
