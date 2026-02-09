import {
  ChevronDownIcon,
  ChevronUpIcon,
  ExternalLinkIcon,
  MessageCircleWarningIcon,
  SquareChevronRightIcon
} from "lucide-react"
import { Link } from "@tanstack/react-router"
import { useState } from "react"
import { AuditedJobIcon } from "../icons/audited_job_icon"
import { TagIcon } from "../icons/tag"
import { StatusIndicator } from "../status_indicator"
import { Button } from "../ui/button"
import { Collapsible, CollapsibleContent, CollapsibleTrigger } from "../ui/collapsible"
import { parseArgs } from "./utils"
import { decodeJobId, isJobAudited } from "@/lib/utils/jobs"
import { cn } from "@/lib/utils"
import { mapJobToStatus } from "@/lib/status"
import { openJobDetails } from "@/lib/navigation"
import { formatDate } from "@/lib/date_fns"
import type { ZodJobInfo } from "@/lib/api/schemas"
import { fieldName, formatNumber, resourceUnits } from "@/launcher/utils"

export interface JobDetailsListProps {
  jobs: ZodJobInfo[]
}

export function JobDetailsList({
  jobs,
  className,
  ...props
}: JobDetailsListProps & React.HTMLAttributes<HTMLDivElement>) {
  return (
    <div {...props} className={cn("flex flex-col gap-4", className)}>
      {!jobs.length ? (
        <div>No jobs</div>
      ) : (
        jobs
          .toSorted((a, b) => b.lastUpdateTime - a.lastUpdateTime)
          .map((job) => (
            <div className="relative" key={job.id}>
              <JobDetails job={job} />
            </div>
          ))
      )}
    </div>
  )
}

export interface JobDetailsProps {
  job: ZodJobInfo
  showDetailsButton?: boolean
}

export function JobDetails({ job, showDetailsButton = true }: JobDetailsProps) {
  const status = mapJobToStatus(job)

  const sessionJob = job.tags.some((tag) => tag === "rstudio-r-session")

  const labelClass = "text-foreground/80"
  const rowClass = "grid col-span-full grid-cols-subgrid gap-x-6"

  const [messageOpen, setMessageOpen] = useState(false)

  return (
    <>
      <div className="relative">
        <h2 className="mb-2 flex items-center gap-2 text-xl">
          {isJobAudited(job) && <AuditedJobIcon />}
          {job.name}
        </h2>
        <div className="absolute top-0 right-0 flex flex-col gap-1">
          <StatusIndicator
            filled
            dot={false}
            title={status.title}
            color={status.color}
            className="justify-center rounded-sm px-2 py-1"
          />
          {showDetailsButton && (
            <div className="relative flex items-center rounded-md bg-secondary text-secondary-foreground shadow-xs hover:bg-secondary/80">
              <Link to={!sessionJob ? "/jobs/$jobId" : "/projects/jobs/$jobId"} params={{ jobId: job.id }}>
                <Button variant="ghost">
                  <SquareChevronRightIcon />
                  Details
                </Button>
              </Link>
              <div className="h-5 w-px bg-primary" />
              <Button
                variant="ghost"
                size="icon"
                onClick={() => {
                  openJobDetails(job, true)
                }}
                title="Open job details in new tab"
                aria-label="Open details in new tab"
              >
                <ExternalLinkIcon />
              </Button>
            </div>
          )}
        </div>
      </div>
      <div className="grid grid-cols-[max-content_1fr] gap-x-6 gap-y-3">
        <div className={rowClass}>
          <div className={labelClass}>Job ID</div>
          <div>{decodeJobId(job.id)}</div>
        </div>

        {typeof job.exitCode === "number" && (
          <div className={rowClass}>
            <div className={labelClass}>Exit code</div>
            <div>{job.exitCode}</div>
          </div>
        )}

        <div className={rowClass}>
          <div className={labelClass}>Host</div>
          <div>{job.host}</div>
        </div>

        <div className={rowClass}>
          <div className={labelClass}>Cluster</div>
          <div>{job.cluster}</div>
        </div>

        <div className={rowClass}>
          <div className={labelClass}>Status</div>
          <div>
            {!job.statusMessage ? (
              <StatusIndicator title={status.title} color={status.color} />
            ) : (
              <Collapsible open={messageOpen} onOpenChange={setMessageOpen}>
                <div className="flex items-center gap-2">
                  <StatusIndicator title={status.title} color={status.color} />
                  <MessageCircleWarningIcon size="1rem" style={{ stroke: `var(--${status.color})` }} />
                  <CollapsibleTrigger asChild>
                    <Button
                      variant="ghost"
                      className="size-7"
                      title={messageOpen ? "Hide status message" : "Show status message"}
                      aria-label={messageOpen ? "Hide status message" : "Show status message"}
                    >
                      {messageOpen ? <ChevronUpIcon /> : <ChevronDownIcon />}
                    </Button>
                  </CollapsibleTrigger>
                </div>
                <CollapsibleContent variant="animated">
                  <pre className="text-sm break-all whitespace-pre-wrap">{job.statusMessage}</pre>
                </CollapsibleContent>
              </Collapsible>
            )}
          </div>
        </div>

        {job.queues[0] && (
          <div className={rowClass}>
            <div className={labelClass}>Queue</div>
            <div>{job.queues[0]}</div>
          </div>
        )}

        {job.container?.image && (
          <div className={rowClass}>
            <div className={labelClass}>Image</div>
            <div>{job.container.image}</div>
          </div>
        )}

        <div className={rowClass}>
          <div className={labelClass}>Submitted</div>
          <div>{formatDate(job.submissionTime)}</div>
        </div>

        <div className={rowClass}>
          <div className={labelClass}>Last updated</div>
          <div>{formatDate(job.lastUpdateTime)}</div>
        </div>

        {job.workingDirectory && (
          <div className={rowClass}>
            <div className={labelClass}>Working directory</div>
            <div>{job.workingDirectory}</div>
          </div>
        )}

        {job.exe && (
          <div className={rowClass}>
            <div className={labelClass}>Executable</div>
            <div>{job.exe}</div>
          </div>
        )}

        {!!job.args.length && (
          <div className={rowClass}>
            <div className={labelClass}>Arguments</div>
            <div className="overflow-x-auto pt-[0.15em]">
              {parseArgs(job.args).map(({ arg, value }, index) => (
                <div key={index} className="mb-1 text-sm">
                  <pre>
                    <span className="text-argument">{arg}</span> {value}
                  </pre>
                </div>
              ))}
            </div>
          </div>
        )}

        {!!job.tags.length && (
          <div className={rowClass}>
            <div className={labelClass}>Tags</div>
            <div className="flex flex-wrap gap-1">
              {job.tags.map((tag, index) => (
                <div
                  className="flex items-center rounded-sm bg-input/60 px-[0.3rem] py-[0.15rem] text-xs high-c:bg-accent high-c:text-accent-foreground"
                  key={index}
                >
                  <TagIcon className="mr-1 inline-block size-4 opacity-50 high-c:opacity-100" />
                  {tag}
                </div>
              ))}
            </div>
          </div>
        )}

        {!!job.resourceLimits.length && (
          <div className={rowClass}>
            <div className={labelClass}>Resource limits</div>
            <div className="flex flex-wrap gap-1">
              {job.resourceLimits.map((lim, index) => {
                const units = resourceUnits(lim.type)
                return (
                  <div
                    className="flex items-center rounded-sm bg-input/60 px-[0.3rem] py-[0.15rem] text-xs high-c:bg-accent high-c:text-accent-foreground"
                    key={index}
                  >
                    {fieldName(lim.type)}: {formatNumber(lim.value, resourceUnits(lim.type))}
                    {units && <span className="ml-1">({units})</span>}
                  </div>
                )
              })}
            </div>
          </div>
        )}

        {!!job.placementConstraints.length && (
          <div className={rowClass}>
            <div className={labelClass}>Placement constraints</div>
            <div className="flex flex-wrap gap-1">
              {job.placementConstraints.map((pl, index) => {
                return (
                  <div
                    className="flex items-center rounded-sm bg-input px-[0.3rem] py-[0.15rem] text-xs high-c:bg-accent high-c:text-accent-foreground"
                    key={index}
                  >
                    {pl.name}
                    {!!pl.value && <span>: {pl.value}</span>}
                  </div>
                )
              })}
            </div>
          </div>
        )}
      </div>
    </>
  )
}
