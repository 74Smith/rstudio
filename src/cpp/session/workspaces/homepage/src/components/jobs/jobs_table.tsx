import { Link, useNavigate } from "@tanstack/react-router"
import {
  flexRender,
  getCoreRowModel,
  getSortedRowModel,
  useReactTable,
  type ColumnDef,
  type VisibilityState
} from "@tanstack/react-table"
import { ArrowDownIcon, ArrowUpIcon, ListIcon } from "lucide-react"
import { useMemo, useState } from "react"
import { CountupComponent } from "../duration"
import { AuditedJobIcon } from "../icons/audited_job_icon"
import { ColumnVisibilityPopover } from "../projects/column_visibility_popover"
import { Button } from "../ui/button"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "../ui/tooltip"
import { decodeJobId, getAuditedJobId, isJobAudited, isJobTerminal } from "@/lib/utils/jobs"
import { cn } from "@/lib/utils"
import { formatDate, formatRelativeDate } from "@/lib/date_fns"
import type { ZodJob } from "@/lib/api/schemas"

export type JobsTableRow = ZodJob

export interface JobsTableProps {
  data: JobsTableRow[]
}

export function JobsTable({ data }: JobsTableProps) {
  const [columnVisibility, setColumnVisibility] = useState<VisibilityState>({
    id: false,
    queue: false,
    image: false
  })

  const navigate = useNavigate()

  const columns: ColumnDef<JobsTableRow>[] = useMemo(
    () => [
      {
        accessorKey: "pwb-audited-job",
        accessorFn: (row) => isJobAudited(row),
        enableHiding: false,
        enableSorting: false,
        header({ table }) {
          return <ColumnVisibilityPopover table={table} />
        },
        cell: ({ getValue }) => {
          return getValue() ? <AuditedJobIcon /> : null
        }
      },
      {
        accessorKey: "name",
        header: "Name",
        enableHiding: false
      },
      {
        accessorKey: "status",
        header: "Status"
      },
      {
        accessorKey: "duration",
        accessorFn: (row) => {
          const createdAt = row.submissionTime
          const end = row.exitCode !== undefined ? row.lastUpdateTime : new Date().getTime()
          return Math.abs(end - createdAt)
        },
        header: "Duration",
        cell: ({ row }) => {
          return (
            <CountupComponent
              start={row.original.submissionTime}
              end={isJobTerminal(row.original.status) ? row.original.lastUpdateTime : undefined}
            />
          )
        }
      },
      {
        accessorKey: "createdAt",
        accessorFn: (row) => row.submissionTime,
        header: "Start Time",
        cell: ({ row }) => {
          return (
            <TooltipProvider>
              <Tooltip>
                <TooltipTrigger>
                  <span className="whitespace-nowrap">{formatRelativeDate(row.getValue<number>("createdAt"))}</span>
                </TooltipTrigger>
                <TooltipContent>
                  <div>{formatDate(row.getValue<number>("createdAt"))}</div>
                </TooltipContent>
              </Tooltip>
            </TooltipProvider>
          )
        }
      },
      {
        accessorKey: "runtime",
        accessorFn: (row) =>
          row.tags
            .find((tag) => tag.startsWith("job-runtime-env"))
            ?.split(":")
            .at(1),
        header: "Language"
      },
      {
        accessorKey: "host",
        header: "Host",
        meta: {
          columnGroup: "Launcher"
        }
      },
      {
        accessorKey: "cluster",
        header: "Cluster",
        meta: {
          columnGroup: "Launcher"
        }
      },
      {
        accessorKey: "id",
        header: "Job ID",
        meta: {
          columnGroup: "Launcher"
        },
        cell: ({ getValue }) => <span>{decodeJobId(getValue<string>())}</span>
      },
      {
        accessorKey: "queue",
        header: "Queue",
        meta: {
          columnGroup: "Launcher"
        }
      },
      {
        accessorKey: "image",
        header: "Image",
        meta: {
          columnGroup: "Launcher"
        }
      },
      {
        accessorKey: "actions",
        enableHiding: false,
        enableSorting: false,
        header: undefined,
        cell: ({ row }) => {
          // The legacy homepage requires `job` and `auditedJob` search params
          // when deep linking to jobs. When the legacy homepage is removed, we
          // can simplify to a single search parameter so clients do not
          // require a priori knowledge about the job.
          const jobId = getAuditedJobId(row.original) ?? row.original.id
          const search = isJobAudited(row.original) ? { auditedJob: jobId } : { job: jobId }
          return (
            <Link to="/jobs/$jobId" params={{ jobId }} mask={{ to: "/", search }}>
              <Button variant="link" size="sm">
                <ListIcon className="size-4" />
                Details
              </Button>
            </Link>
          )
        }
      }
    ],
    [navigate]
  )

  const table = useReactTable({
    data,
    columns,
    getCoreRowModel: getCoreRowModel(),
    getSortedRowModel: getSortedRowModel(),
    sortingFns: {
      // Custom sorting function defined for the ProjectsTable only
      grouped: () => 0
    },
    state: {
      columnVisibility
    },
    onColumnVisibilityChange: setColumnVisibility
  })
  return (
    <div className="p-6">
      <div className="overflow-x-auto rounded-lg">
        <table className="w-full text-sm" aria-label="Jobs table">
          <thead>
            {table.getHeaderGroups().map((headerGroup) => (
              <tr key={headerGroup.id}>
                {headerGroup.headers.map((header) => {
                  return (
                    <th
                      key={header.id}
                      colSpan={header.colSpan}
                      className={cn(
                        "px-4 py-3 text-left",
                        // If the header is undefined, no padding
                        header.column.columnDef.header === undefined && "px-0"
                      )}
                    >
                      {header.isPlaceholder || header.column.columnDef.meta?.isPlaceholder ? null : (
                        <>
                          <div
                            onClick={header.column.getToggleSortingHandler()}
                            className={cn(
                              header.column.getCanSort() &&
                                "flex cursor-pointer items-center gap-0.5 transition-colors select-none hover:text-posit-blue"
                            )}
                          >
                            {flexRender(header.column.columnDef.header, header.getContext())}
                            {{
                              asc: <ArrowUpIcon className="size-4" />,
                              desc: <ArrowDownIcon className="size-4" />
                            }[header.column.getIsSorted() as string] ?? null}
                          </div>
                        </>
                      )}
                    </th>
                  )
                })}
              </tr>
            ))}
          </thead>
          <tbody className="">
            {table.getRowModel().rows.map((row, index) => {
              const lastRowIndex = (row.getParentRow()?.subRows.length ?? 1) - 1
              const lastRow = row.getParentRow()?.subRows[lastRowIndex]
              const isLastRow = lastRow?.id === row.id

              return (
                <tr
                  key={row.id}
                  aria-label={row.original.name}
                  className={cn(
                    "transition-colors hover:bg-input/50",
                    "-outline-offset-1 high-c:hover:bg-input/25 high-c:hover:outline high-c:hover:outline-input",
                    isLastRow && "border-b",
                    index === 0 && "border-t"
                  )}
                >
                  {row.getVisibleCells().map((cell) => {
                    return (
                      <td
                        key={cell.id}
                        className={cn(
                          "px-4 py-3",
                          // If the header is undefined, no padding
                          cell.column.columnDef.header === undefined && "px-0"
                        )}
                        onClick={row.getToggleExpandedHandler()}
                      >
                        {flexRender(cell.column.columnDef.cell, cell.getContext())}
                      </td>
                    )
                  })}
                </tr>
              )
            })}
          </tbody>
        </table>
      </div>
    </div>
  )
}
