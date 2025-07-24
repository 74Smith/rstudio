import {
  flexRender,
  getCoreRowModel,
  getExpandedRowModel,
  getGroupedRowModel,
  getSortedRowModel,
  useReactTable
} from "@tanstack/react-table"

import { useIsMutating } from "@tanstack/react-query"
import type { ColumnDef, RowData, SortingFn } from "@tanstack/react-table"
import { ArrowDownIcon, ArrowUpIcon, CirclePlusIcon, ListIcon, Settings2, Share2Icon } from "lucide-react"
import { useShallow } from "zustand/shallow"
import React from "react"
import { JupyterLabIcon } from "../icons/jupyter_lab_icon"
import { JupyterNotebookIcon } from "../icons/jupyter_notebook_icon"
import { PositronIcon } from "../icons/positron_icon"
import { RStudioIcon } from "../icons/rstudio_icon"
import { VSCodeIcon } from "../icons/vscode_icon"
import { Button } from "../ui/button"
import { Skeleton } from "../ui/skeleton"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "../ui/tooltip"
import { useProjectsTableStore } from "./projects_table_store"
import { SessionDetailsDialog } from "./session_details"
import { SessionName } from "./session_name"

import "./projects_table.css"
import { SessionStatusCell, type SessionStatusCellProps } from "./status_cell"
import { Checkbox } from "@/components/ui/checkbox"
import { type Workbench } from "@/lib/workbenches"
import { cn, groupedSort } from "@/lib/utils"
import { useSettingsStore } from "@/lib/settings/settings_store"
import { formatDate, formatRelativeDate } from "@/lib/date_fns"
import type { ZodLaunchParameters } from "@/lib/api/schemas"
import { useLauncherStore } from "@/launcher/launcher_store"
import { Popover, PopoverContent, PopoverTrigger } from "@/components/ui/popover"

export interface ProjectRow {
  id: string
  projectId?: string | null
  type: "project"
  name: string
  path: string
  workbenches: Workbench[]
  owner?: string
  shared?: boolean
  sharedAt?: number
  usedAt?: number
  createdAt?: number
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
  }
}

const ProjectLogo = ({ project }: { project: SessionRow }) => {
  switch (project.workbench) {
    case "JupyterLab":
      return <JupyterLabIcon className="size-5" />
    case "Jupyter Notebook":
      return <JupyterNotebookIcon className="size-5" />
    case "Positron":
      return <PositronIcon className="size-5" />
    case "RStudio":
      return <RStudioIcon className="size-5" />
    case "VS Code":
      return <VSCodeIcon className="size-5" />
    default:
      return <Skeleton className="size-5 rounded-full" />
  }
}

interface ProjectsTableProps {
  data: ProjectTableRow[]
  className?: string
}

export function ProjectsTable({
  data,
  className,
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

  const freshSessions = useSettingsStore((state) => state.freshSessions)

  // Disable row selection when there are ongoing mutations
  const enableRowSelection = useIsMutating({ mutationKey: ["row-action"] }) === 0

  const columns = React.useMemo<ColumnDef<ProjectTableRow>[]>(
    () => [
      {
        accessorKey: "checkbox",
        enableSorting: false,
        enableHiding: false,
        header: "",
        meta: {
          isPlaceholder: true
        },
        cell: ({ row }) => {
          if (row.original.type === "project") {
            return null
          }

          return (
            <div className="flex items-center justify-between">
              <Checkbox
                checked={row.getIsSelected()}
                disabled={!row.getCanSelect()}
                onCheckedChange={row.getToggleSelectedHandler()}
                className="cursor-pointer"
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
          const isFirstRow = parentRow?.subRows.findIndex((r) => r.id === row.id) === 0
          if (isFirstRow) {
            return (
              <span className={cn("whitespace-nowrap", !Boolean(row.original.name) && "opacity-50")}>
                {row.original.name ?? "(no project)"}
              </span>
            )
          }
        }
      },
      {
        accessorKey: "sessionName",
        header: "Session",
        enableHiding: false,
        sortingFn: "grouped",
        cell: ({ row }) => {
          if (row.original.type === "project") {
            const project = {
              id: row.original.id,
              name: row.original.name,
              path: row.original.path,
              workbenches: row.original.workbenches
            }
            return (
              <Button
                variant="link"
                className="-ml-3 cursor-pointer whitespace-nowrap text-posit-blue hover:underline"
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
              <ProjectLogo project={row.original} />
              <SessionName session={row.original} />
            </div>
          )
        }
      },
      {
        accessorKey: "path",
        header: "Directory",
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
                <Tooltip delayDuration={700}>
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
        accessorKey: "actions",
        enableHiding: false,
        enableSorting: false,
        header({ table }) {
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
          if (row.original.type === "session") {
            return (
              <Button variant="ghost" size="sm" onClick={() => setSessionId(row.original.id)}>
                <ListIcon />
                Details
              </Button>
            )
          }
        }
      }
    ],
    [freshSessions, setLauncherOpen, setLauncherProject]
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
      grouping: ["name"]
    },
    onColumnVisibilityChange: setColumnVisibility,
    onRowSelectionChange: setRowSelection,
    onSortingChange: setSorting,
    sortDescFirst: false,
    debugTable: true,
    debugHeaders: true,
    debugColumns: false
  })

  return (
    <div className={cn("p-6", className)} {...props}>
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

                return (
                  <tr
                    key={row.id}
                    className={cn(
                      "transition-colors hover:bg-input/50",
                      "-outline-offset-1 high-c:hover:bg-input/25 high-c:hover:outline high-c:hover:outline-input",
                      isLastRow && "border-b",
                      index === 0 && "border-t",
                      freshSessions.has(row.id) && "border-y-px border border-transparent bg-posit-blue/10"
                    )}
                  >
                    {row.getVisibleCells().map((cell) => {
                      return (
                        <td key={cell.id} className="relative z-10 px-4 py-3" onClick={row.getToggleExpandedHandler()}>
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
