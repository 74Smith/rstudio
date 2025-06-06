import React, { useState } from "react"

import {
  flexRender,
  getCoreRowModel,
  getExpandedRowModel,
  getGroupedRowModel,
  getSortedRowModel,
  useReactTable
} from "@tanstack/react-table"

import { Checkbox } from "@/components/ui/checkbox"
import { Popover, PopoverContent, PopoverTrigger } from "@/components/ui/popover"
import { useLauncherStore, type LauncherOptions } from "@/launcher/launcher_store"
import { formatDate, formatRelativeDate } from "@/lib/date_fns"
import { cn } from "@/lib/utils"
import { type Workbench } from "@/lib/workbenches"
import type {
  ColumnDef,
  RowData,
  RowSelectionState,
  SortingFn,
  SortingState,
  VisibilityState
} from "@tanstack/react-table"
import { cva } from "class-variance-authority"
import { ArrowDownIcon, ArrowUpIcon, CirclePlusIcon, Settings2 } from "lucide-react"
import { JupyterLabIcon } from "../icons/jupyter_lab_icon"
import { JupyterNotebookIcon } from "../icons/jupyter_notebook_icon"
import { PositronIcon } from "../icons/positron_icon"
import { RStudioIcon } from "../icons/rstudio_icon"
import { VSCodeIcon } from "../icons/vscode_icon"
import { Button } from "../ui/button"
import { Skeleton } from "../ui/skeleton"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "../ui/tooltip"
import { SessionName } from "./session_name"
import type { ZodLaunchParameters } from "./utils"

export interface ProjectRow {
  id: string
  projectId?: string | null
  type: "project"
  name: string
  path: string
  workbenches: Workbench[]
  owner?: string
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
  workbench?: "RStudio" | "VS Code" | "JupyterLab" | "Jupyter Notebook" | "Positron"
  projectWorkbenches?: Workbench[]
  status?: {
    name: string
    title: string
    description: string
    color: "grey50" | "gold" | "orange-super-pale" | "red-orange" | "red" | "med-blue" | "olive"
    interactionEnabled: boolean
    navigationEnabled: boolean
    promptRequired: boolean
  }
  name?: string
  owner?: string
  usedAt?: number
  createdAt?: number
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

const ProjectStatus = ({ project }: { project: SessionRow }) => {
  const indicator = cva("rounded-full size-3 inline-block", {
    variants: {
      color: {
        grey50: "bg-status-grey-50",
        gold: "bg-status-gold",
        "orange-super-pale": "bg-status-orange-super-pale",
        "red-orange": "bg-status-red-orange",
        red: "bg-status-red",
        "med-blue": "bg-status-med-blue",
        olive: "bg-status-olive"
      },
      animated: {
        false: null,
        true: "animate-pulse"
      }
    },
    defaultVariants: {
      color: "grey50",
      animated: false
    }
  })

  return (
    <span className="flex items-center">
      <span className={cn(indicator({ color: project.status?.color }), "mr-1")} />
      {project.status?.title}
    </span>
  )
}

interface ProjectsTableProps {
  data: ProjectTableRow[]
  enableRowSelection: boolean
  rowSelection: RowSelectionState
  onRowSelectionChange?: (rowSelectionState: RowSelectionState) => void
}

export function ProjectsTable({
  data,
  enableRowSelection = true,
  rowSelection = {},
  onRowSelectionChange
}: ProjectsTableProps) {
  // Hoist @tanstack/react-table state to our component
  const [sorting, setSorting] = useState<SortingState>([])
  const [columnVisibility, setColumnVisibility] = useState<VisibilityState>({})

  const setLauncherOptions = useLauncherStore((state) => state.setLauncherOptions)
  const setLauncherOpen = useLauncherStore((state) => state.setLauncherOpen)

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
        header: "Project name",
        sortingFn: "grouped",
        cell: ({ row }) => {
          // Only display the project name for the first row in the group
          const isFirstRow = row.id === row.getParentRow()?.subRows[0].id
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
        header: "Session name",
        sortingFn: "grouped",
        cell: ({ row }) => {
          if (row.original.type === "project") {
            const launcherOptions: LauncherOptions = {
              project: {
                id: row.original.id,
                name: row.original.name,
                path: row.original.path
              },
              session: undefined,
              workbenches: row.original.workbenches,
              workbench: undefined
            }

            return (
              <Button
                variant="link"
                className="-ml-3 cursor-pointer whitespace-nowrap text-posit-blue hover:underline"
                onClick={() => {
                  setLauncherOptions(launcherOptions)
                  setLauncherOpen(true)
                }}
              >
                <CirclePlusIcon className="size-5" /> Create new session
              </Button>
            )
          }
          return (
            <div className="flex flex-row items-center gap-2">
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
        header: "Last used",
        sortingFn: "grouped",
        cell: ({ row }) => {
          if (row.original.usedAt) {
            return (
              <TooltipProvider>
                <Tooltip delayDuration={700}>
                  <TooltipTrigger>
                    <span className="whitespace-nowrap">{formatRelativeDate(row.original.usedAt)}</span>
                  </TooltipTrigger>
                  <TooltipContent>
                    <div>{formatDate(row.original.usedAt)}</div>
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
        header: "Status",
        sortingFn: "grouped",
        cell: ({ row }) => {
          if (row.original.type === "session") {
            const status = row.original.status
            if (status && status.description !== "") {
              return (
                <TooltipProvider>
                  <Tooltip delayDuration={700}>
                    <TooltipTrigger>
                      <ProjectStatus project={row.original} />
                    </TooltipTrigger>
                    <TooltipContent>
                      <div>{status.description}</div>
                    </TooltipContent>
                  </Tooltip>
                </TooltipProvider>
              )
            } else {
              return <ProjectStatus project={row.original} />
            }
          }
        }
      },
      {
        accessorKey: "owner",
        header: "Owner",
        sortingFn: "grouped"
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
        }
      }
    ],
    []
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
      grouped: (rowA, rowB, columnId) => {
        // If there are subRows
        if (rowA.subRows.length && rowB.subRows.length) {
          // Sort subRows of rowA
          const rowASubRows = [...rowA.subRows].sort((subRowA, subRowB) => {
            const subValueA = subRowA.getValue(columnId)?.toString() ?? ""
            const subValueB = subRowB.getValue(columnId)?.toString() ?? ""
            return subValueA.localeCompare(subValueB)
          })

          // Sort subRows of rowB
          const rowBSubRows = [...rowB.subRows].sort((subRowA, subRowB) => {
            const subValueA = subRowA.getValue(columnId)?.toString() ?? ""
            const subValueB = subRowB.getValue(columnId)?.toString() ?? ""
            return subValueA.localeCompare(subValueB)
          })

          // If the sorting is descending, get the last subRow
          const indexA = sorting.at(0)?.desc ? rowASubRows.length - 1 : 0
          const indexB = sorting.at(0)?.desc ? rowBSubRows.length - 1 : 0

          const subRowA = rowASubRows[indexA].getValue(columnId)?.toString() ?? ""
          const subRowB = rowBSubRows[indexB].getValue(columnId)?.toString() ?? ""

          return subRowA.localeCompare(subRowB)
        }

        // If only one of the rows has subRows
        if (rowA.subRows.length) return -1
        if (rowB.subRows.length) return 1

        // If neither of the rows has subRows
        const valueA = rowA.getValue(columnId)?.toString() ?? ""
        const valueB = rowB.getValue(columnId)?.toString() ?? ""
        return valueA.localeCompare(valueB)
      }
    },
    initialState: {
      expanded: true,
      grouping: ["name"]
    },
    onColumnVisibilityChange: setColumnVisibility,
    onRowSelectionChange: (updater) => {
      // The on[State]Change callbacks work exactly like React setState functions, so the updater is either a new state
      // value or a callback function. This requires we handle both cases and we do that here to simplify the
      // component's interface.
      // https://tanstack.com/table/v8/docs/framework/react/guide/table-state#2-updaters-can-either-be-raw-values-or-callback-functions
      const newValue = updater instanceof Function ? updater(rowSelection) : updater
      onRowSelectionChange?.(newValue)
    },
    onSortingChange: setSorting,
    debugTable: true,
    debugHeaders: true,
    debugColumns: false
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
                    <th key={header.id} colSpan={header.colSpan} className="px-4 py-3 text-left">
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
                    // Skip the parent row
                    if (row.depth === 0) {
                      return null
                    }
                    return (
                      <td key={cell.id} className="px-4 py-3" onClick={row.getToggleExpandedHandler()}>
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
