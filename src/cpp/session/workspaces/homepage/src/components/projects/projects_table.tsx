import {
  flexRender,
  getCoreRowModel,
  getExpandedRowModel,
  getGroupedRowModel,
  getSortedRowModel,
  useReactTable
} from "@tanstack/react-table"

import { useIsMutating } from "@tanstack/react-query"
import type { ColumnDef, Getter, RowData, SortingFn } from "@tanstack/react-table"
import { ArrowDownIcon, ArrowUpIcon, CirclePlusIcon, ListIcon, Share2Icon } from "lucide-react"
import React from "react"
import { useShallow } from "zustand/shallow"
import { ProjectLogo } from "../icons/project_logo"
import { Button } from "../ui/button"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "../ui/tooltip"
import { ColumnVisibilityPopover } from "./column_visibility_popover"
import { ProjectNameCell } from "./project_name_cell"
import "./projects_table.css"
import { useProjectsTableStore } from "./projects_table_store"
import { SessionDetailsDialog } from "./session_details"
import { SessionName } from "./session_name"
import { SessionStatusCell, type SessionStatusCellProps } from "./status_cell"
import { RemoveProjectButton } from "./remove_project"
import { Checkbox } from "@/components/ui/checkbox"
import { Positron, VSCode, type Workbench } from "@/lib/workbenches"
import { cn, groupedSort } from "@/lib/utils"
import { useLauncherStore, useWorkbenches } from "@/launcher/launcher_store"
import { useSettingsStore } from "@/lib/settings"
import { formatDate, formatRelativeDate } from "@/lib/date_fns"
import type { ZodLaunchParameters } from "@/lib/api/schemas"

import "./projects_table.css"
import { useLauncherGetInfo } from "@/lib/api/queries"

export interface ProjectRow {
  id: string
  ids: Map<string, string>
  projectId?: string | null
  type: "project"
  name: string
  path: string
  lastEditor: Workbench
  workbenches: Workbench[]
  owner?: string
  shared?: boolean
  sharedAt?: number
  usedAt?: number
  createdAt?: number
  notFound?: boolean
}

export interface SessionRow {
  id: string
  projectId?: string | null
  type: "session"
  launch_parameters?: ZodLaunchParameters
  url: string
  path?: string
  sessionName?: string
  workbench?: Workbench
  projectWorkbenches?: Workbench[]
  projectLastEditor?: Workbench
  projectNotFound?: boolean
  runtime?: string
  statusMessage?: string
  name?: string
  owner?: string
  shared?: boolean
  sharedAt?: number
  usedAt?: number
  createdAt?: number
  status?: SessionStatusCellProps & {
    interactionEnabled: boolean
    navigationEnabled: boolean
    promptRequired: boolean
  }
  // props from active job
  latestJob?: {
    host: string
    cluster: string
    id: string
    queue?: string
    image?: string
    profile?: string
  }
}

export type ProjectTableRow = SessionRow | ProjectRow

// Extend the SortingFns interface to include the custom sorting function
declare module "@tanstack/table-core" {
  interface SortingFns {
    grouped: SortingFn<ProjectTableRow>
  }
}

declare module "@tanstack/react-table" {
  // eslint-disable-next-line @typescript-eslint/no-unused-vars
  interface ColumnMeta<TData extends RowData, TValue> {
    isPlaceholder?: boolean
    columnGroup?: string
  }
}

interface ProjectsTableProps {
  data: ProjectTableRow[]
  className?: string
  showRemoveProjects?: boolean
}

export function ProjectsTable({
  data,
  className,
  showRemoveProjects = true,
  ...props
}: ProjectsTableProps & React.HTMLAttributes<HTMLDivElement>) {
  // Table state
  const { sorting, setSorting, rowSelection, setRowSelection, columnVisibility, setColumnVisibility } =
    useProjectsTableStore(
      useShallow((state) => ({
        sorting: state.sorting,
        setSorting: state.setSorting,
        rowSelection: state.rowSelection,
        setRowSelection: state.setRowSelection,
        columnVisibility: state.columnVisibility,
        setColumnVisibility: state.setColumnVisibility
      }))
    )

  // Session Details Dialog
  const [sessionId, setSessionId] = React.useState<string>()

  // Launcher state
  const setLauncherProject = useLauncherStore((state) => state.setLauncherProject)
  const setLauncherOpen = useLauncherStore((state) => state.setLauncherOpen)
  const { data: launcherInfo } = useLauncherGetInfo()
  const availableWorkbenches = useWorkbenches(
    launcherInfo ?? {
      workbenches: {
        JupyterLab: undefined,
        "Jupyter Notebook": undefined,
        Positron: undefined,
        RStudio: undefined,
        "VS Code": undefined
      }
    }
  )

  const freshSessions = useSettingsStore((state) => state.freshSessions)

  // Disable row selection when there are ongoing mutations
  const enableRowSelection = useIsMutating({ mutationKey: ["row-action"] }) === 0

  const nowrap = ({ getValue }: { getValue: Getter<string> }) => {
    return <span className="whitespace-nowrap">{getValue()}</span>
  }

  const columns = React.useMemo<ColumnDef<ProjectTableRow>[]>(
    () => [
      {
        accessorKey: "projectId",
        accessorFn: (row) => row.projectId,
        enableSorting: false,
        enableHiding: false,
        header: ({ table }) => {
          return <ColumnVisibilityPopover table={table} />
        },
        cell: ({ row }) => {
          if (row.original.type === "project") {
            return null
          }

          return (
            <div className="flex items-center justify-center">
              <Checkbox
                checked={row.getIsSelected()}
                disabled={!row.getCanSelect()}
                onCheckedChange={row.getToggleSelectedHandler()}
                className="cursor-pointer"
                aria-label={`${row.getIsSelected() ? "Deselect" : "select"} ${row.original.sessionName ?? "row"}`}
                title={`${row.getIsSelected() ? "Deselect" : "select"} ${row.original.sessionName ?? "row"}`}
              />
            </div>
          )
        }
      },
      {
        accessorKey: "name",
        accessorFn: (row) => row.name ?? "",
        enableHiding: false,
        header: "Project",
        sortingFn: "grouped",
        cell: ({ row, table }) => {
          // Only display the project name for the first row in the group
          const parentId = row.getParentRow()?.id
          const parentRow = table.getSortedRowModel().rows.find((r) => r.id === parentId)
          const isFirstRow = parentRow?.subRows.at(0)?.id === row.id
          const isLastRow = parentRow?.subRows.at(-1)?.id === row.id
          const workbenches = new Set(availableWorkbenches).intersection(
            new Set([
              ...((row.original.type === "project" ? row.original.workbenches : row.original.projectWorkbenches) ?? []),
              // JupyterLab, TODO: put back in when JupyterLab has project support
              Positron,
              VSCode
            ])
          )
          const position = isFirstRow && isLastRow ? "only" : isFirstRow ? "first" : isLastRow ? "last" : "middle"
          return (
            <ProjectNameCell
              workbenches={Array.from(workbenches)}
              name={row.original.name}
              notFound={row.original.type === "project" ? row.original.notFound : row.original.projectNotFound}
              position={position}
            />
          )
        }
      },
      {
        accessorKey: "sessionName",
        header: "Session",
        enableHiding: false,
        sortingFn: "grouped",
        cell: ({ row }) => {
          if (row.original.type === "project") {
            if (row.original.notFound) {
              return null
            }
            const project = {
              id: row.original.id,
              ids: row.original.ids,
              name: row.original.name,
              path: row.original.path,
              workbenches: row.original.workbenches,
              last_editor: row.original.lastEditor
            }
            return (
              <Button
                variant="link"
                className="-ml-3 cursor-pointer whitespace-nowrap text-posit-blue opacity-70 group-hover:opacity-100 hover:underline focus:opacity-100 high-c:opacity-100"
                onClick={() => {
                  setLauncherProject(project)
                  setLauncherOpen(true)
                }}
              >
                <CirclePlusIcon className="size-5" /> Create new session
              </Button>
            )
          }
          return (
            <div className="flex flex-row items-center gap-2">
              {freshSessions.has(row.id) && (
                <div className="m-1 size-2 animate-(--fade-in) rounded-full bg-posit-blue" />
              )}
              <ProjectLogo workbench={row.original.workbench} />
              <SessionName session={row.original} />
            </div>
          )
        }
      },
      {
        accessorKey: "path",
        header: "Path",
        sortingFn: "grouped"
      },
      {
        accessorKey: "usedAt",
        accessorFn: (row) => row.usedAt,
        header: "Last used",
        sortingFn: "grouped",
        cell: ({ row, getValue }) => {
          if (row.original.usedAt) {
            return (
              <TooltipProvider>
                <Tooltip>
                  <TooltipTrigger>
                    <span className="whitespace-nowrap">{formatRelativeDate(getValue<number>())}</span>
                  </TooltipTrigger>
                  <TooltipContent>
                    <div>{formatDate(getValue<number>())}</div>
                  </TooltipContent>
                </Tooltip>
              </TooltipProvider>
            )
          }
          return ""
        }
      },
      {
        accessorKey: "createdAt",
        header: "Created",
        sortingFn: "grouped",
        cell: ({ row }) => {
          if (row.original.createdAt) {
            return (
              <TooltipProvider>
                <Tooltip>
                  <TooltipTrigger>
                    <span className="whitespace-nowrap">{formatRelativeDate(row.original.createdAt)}</span>
                  </TooltipTrigger>
                  <TooltipContent>
                    <div>{formatDate(row.original.createdAt)}</div>
                  </TooltipContent>
                </Tooltip>
              </TooltipProvider>
            )
          }
          return ""
        }
      },
      {
        accessorKey: "runtime",
        header: "Runtime",
        sortingFn: "grouped"
      },
      {
        accessorKey: "status",
        accessorFn: (row) => (row.type === "session" ? row.status?.title : undefined),
        header: "Status",
        sortingFn: "grouped",
        cell: ({ row, getValue }) => {
          if (row.original.type === "session" && row.original.status) {
            const status = row.original.status
            return (
              <SessionStatusCell
                id={row.original.id}
                name={status.name}
                title={getValue<string>()}
                description={status.description}
                color={status.color}
              />
            )
          }
        }
      },
      {
        accessorKey: "owner",
        header: "Owner",
        sortingFn: "grouped",
        cell: ({ row, getValue }) => {
          return (
            <TooltipProvider>
              <Tooltip>
                <TooltipTrigger className="flex items-center gap-1">
                  {row.original.shared && <Share2Icon className="size-4" />}
                  {getValue<string>()}
                </TooltipTrigger>
                {row.original.sharedAt && (
                  <TooltipContent>
                    <div>Shared at {formatDate(row.original.sharedAt)}</div>
                  </TooltipContent>
                )}
              </Tooltip>
            </TooltipProvider>
          )
        }
      },
      {
        accessorKey: "host",
        accessorFn: (row) => (row.type === "session" ? row.latestJob?.host : undefined),
        header: "Host",
        sortingFn: "grouped",
        meta: {
          columnGroup: "Launcher"
        }
      },
      {
        accessorKey: "cluster",
        accessorFn: (row) => (row.type === "session" ? row.latestJob?.cluster : undefined),
        header: "Cluster",
        sortingFn: "grouped",
        meta: {
          columnGroup: "Launcher"
        }
      },
      {
        accessorKey: "jobId",
        accessorFn: (row) => (row.type === "session" ? row.latestJob?.id : undefined),
        header: "Job ID",
        sortingFn: "grouped",
        meta: {
          columnGroup: "Launcher"
        },
        cell: nowrap
      },
      {
        accessorKey: "queue",
        accessorFn: (row) => (row.type === "session" ? row.latestJob?.queue : undefined),
        header: "Queue",
        sortingFn: "grouped",
        meta: {
          columnGroup: "Launcher"
        },
        cell: nowrap
      },
      {
        accessorKey: "image",
        accessorFn: (row) => (row.type === "session" ? row.latestJob?.image : undefined),
        header: "Image",
        sortingFn: "grouped",
        meta: {
          columnGroup: "Launcher"
        },
        cell: nowrap
      },
      {
        accessorKey: "awsRole",
        accessorFn: (row) => (row.type === "session" ? row.launch_parameters?.aws_role : undefined),
        header: "AWS Role",
        sortingFn: "grouped",
        meta: {
          columnGroup: "Credentials"
        },
        cell: nowrap
      },
      {
        accessorKey: "databricksInstance",
        accessorFn: (row) => (row.type === "session" ? row.launch_parameters?.databricks_instance : undefined),
        header: "Databricks Instance",
        sortingFn: "grouped",
        meta: {
          columnGroup: "Credentials"
        },
        cell: nowrap
      },
      {
        accessorKey: "snowflakeRole",
        accessorFn: (row) => (row.type === "session" ? row.launch_parameters?.snowflake_role : undefined),
        header: "Snowflake Role",
        sortingFn: "grouped",
        meta: {
          columnGroup: "Credentials"
        },
        cell: nowrap
      },
      {
        accessorKey: "actions",
        meta: {
          isPlaceholder: true
        },
        enableHiding: false,
        enableSorting: false,
        cell: ({ row }) => {
          if (row.original.type === "session") {
            return (
              <Button variant="ghost" size="sm" onClick={() => setSessionId(row.original.id)}>
                <ListIcon />
                Details
              </Button>
            )
          } else if (showRemoveProjects) {
            return <RemoveProjectButton projectId={row.original.id} projectName={row.original.name} />
          }
        }
      }
    ],
    [freshSessions, setLauncherOpen, setLauncherProject, availableWorkbenches, showRemoveProjects]
  )

  const table = useReactTable({
    data,
    columns,
    enableRowSelection,
    getRowId(originalRow) {
      return originalRow.id
    },
    getCoreRowModel: getCoreRowModel(),
    getSortedRowModel: getSortedRowModel(),
    getGroupedRowModel: getGroupedRowModel(),
    getExpandedRowModel: getExpandedRowModel(),
    groupedColumnMode: false,
    state: {
      columnVisibility,
      rowSelection,
      sorting
    },
    sortingFns: {
      grouped: groupedSort
    },
    initialState: {
      expanded: true,
      grouping: ["projectId"]
    },
    onColumnVisibilityChange: setColumnVisibility,
    onRowSelectionChange: setRowSelection,
    onSortingChange: setSorting,
    sortDescFirst: false
  })

  return (
    <div className={cn("p-6", className)} {...props}>
      <div className="overflow-x-auto rounded-lg">
        <table className="w-full text-sm" aria-label="Projects table">
          <thead>
            {table.getHeaderGroups().map((headerGroup) => (
              <tr key={headerGroup.id}>
                {headerGroup.headers.map((header) => {
                  return (
                    <th
                      key={header.id}
                      colSpan={header.colSpan}
                      className="px-4 py-3 text-left"
                      onClick={header.column.getToggleSortingHandler()}
                    >
                      {header.isPlaceholder || header.column.columnDef.meta?.isPlaceholder ? null : (
                        <>
                          <div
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
            {table
              .getRowModel()
              .rows.filter((row) => row.depth > 0) // Filter out the parent rows
              .map((row, index) => {
                const parentId = row.getParentRow()?.id
                const parentRow = table.getSortedRowModel().rows.find((r) => r.id === parentId)
                const lastRowIndex = (parentRow?.subRows.length ?? 1) - 1
                const lastRow = parentRow?.subRows[lastRowIndex]
                const isLastRow = lastRow?.id === row.id
                const sessionName = row.original.type === "session" ? row.original.sessionName : undefined

                return (
                  <tr
                    key={row.id}
                    aria-label={`${row.original.name ?? "No project"}${sessionName ? `: ${sessionName}` : ""}`}
                    className={cn(
                      "group transition-colors hover:bg-input/30",
                      "-outline-offset-1 high-c:hover:bg-input/25 high-c:hover:outline high-c:hover:outline-input",
                      isLastRow && "border-b",
                      index === 0 && "border-t",
                      freshSessions.has(row.id) && "border-y-px border border-transparent bg-posit-blue/10"
                    )}
                  >
                    {row.getVisibleCells().map((cell) => {
                      return (
                        <td
                          key={cell.id}
                          className={cn("relative z-10", cell.column.id !== "projectId" && "px-4 py-3")}
                          onClick={row.getToggleExpandedHandler()}
                          data-testid={`cell-${cell.column.id}-${row.id}`}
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
      {sessionId && (
        <SessionDetailsDialog
          sessionId={sessionId}
          open={Boolean(sessionId)} // Open if sessionId is defined
          onOpenChange={(open) => setSessionId((value) => (open ? value : undefined))} // Set sessionId to undefined when closed
        />
      )}
    </div>
  )
}
