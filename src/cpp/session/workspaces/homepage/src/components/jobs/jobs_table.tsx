import { useNavigate } from "@tanstack/react-router"
import {
  flexRender,
  getCoreRowModel,
  getSortedRowModel,
  useReactTable,
  type ColumnDef,
  type VisibilityState
} from "@tanstack/react-table"
import { ArrowDownIcon, ArrowUpIcon, ListIcon, Settings2 } from "lucide-react"
import { useMemo, useState } from "react"
import { DurationComponent } from "../duration"
import { AuditedJobIcon } from "../icons/audited_job_icon"
import { Button } from "../ui/button"
import { Checkbox } from "../ui/checkbox"
import { Popover, PopoverContent, PopoverTrigger } from "../ui/popover"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "../ui/tooltip"
import { isJobTerminal, isJobAudited, getAuditedJobId } from "@/lib/utils/jobs"
import { cn } from "@/lib/utils"
import { formatDate, formatRelativeDate } from "@/lib/date_fns"
import type { ZodJob } from "@/lib/api/schemas"

export type JobsTableRow = ZodJob

export interface JobsTableProps {
  data: JobsTableRow[]
}

export function JobsTable({ data }: JobsTableProps) {
  const [columnVisibility, setColumnVisibility] = useState<VisibilityState>({})
  const navigate = useNavigate()

  const columns = useMemo<ColumnDef<JobsTableRow>[]>(
    () => [
      {
        accessorKey: "pwb-audited-job",
        accessorFn: (row) => isJobAudited(row),
        header: undefined,
        enableHiding: false,
        enableSorting: false,
        cell: ({ getValue }) => {
          return getValue() ? <AuditedJobIcon /> : null
        }
      },
      {
        accessorKey: "name",
        header: "Job Name",
        enableHiding: false
      },
      {
        accessorKey: "status",
        header: "Job Status"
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
            <DurationComponent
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
        header: "Language"
      },
      {
        accessorKey: "image",
        header: "Image"
      },
      {
        accessorKey: "cluster",
        header: "Cluster Name"
      },
      {
        accessorKey: "actions",
        enableHiding: false,
        enableSorting: false,
        header() {
          return (
            <Popover>
              <PopoverTrigger>
                <Settings2 aria-label="Column settings" />
              </PopoverTrigger>
              <PopoverContent className="w-48">
                <div className="flex flex-col">
                  {table
                    .getAllColumns()
                    .filter((column) => column.getCanHide())
                    .map((column) => (
                      <label key={column.id} className="flex items-center gap-1">
                        <Checkbox
                          checked={column.getIsVisible()}
                          disabled={!column.getCanHide()}
                          onClick={column.getToggleVisibilityHandler()}
                        />
                        {column.columnDef.header?.toString() ?? ""}
                      </label>
                    ))}
                </div>
              </PopoverContent>
            </Popover>
          )
        },
        cell: ({ row }) => {
          return (
            <Button
              variant="ghost"
              size="sm"
              onClick={() => {
                navigate({
                  to: "/jobs/$jobId",
                  params: { jobId: getAuditedJobId(row.original) ?? row.original.id }
                })
              }}
            >
              <ListIcon />
              Details
            </Button>
          )
        }
      }
    ],
    []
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
        <table className="w-full text-sm">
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
                  className={cn(
                    "transition-colors hover:bg-input/50",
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
