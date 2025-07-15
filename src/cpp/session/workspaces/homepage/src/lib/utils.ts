import { sortingFns, type Row, type SortingFn } from "@tanstack/react-table"
import { clsx, type ClassValue } from "clsx"
import { twMerge } from "tailwind-merge"
import type { ProjectTableRow } from "@/components/projects/projects_table"

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

export function isDefined<T>(value: T | undefined): value is T {
  return value !== undefined
}

export function isTruthy<T>(value: T | undefined): value is T {
  return Boolean(value)
}

export function formatSize(bytes: number, precision = 0) {
  const labels = ["B", "KB", "MB", "GB", "TB", "PB"]
  let i = 0
  let divisor = 1
  for (; bytes / divisor >= 1024 && i < labels.length; i++) {
    divisor *= 1024
  }
  if (precision > 0) {
    return `${(bytes / divisor).toFixed(precision)} ${labels[Math.min(labels.length - 1, i)]}`
  }
  return `${Math.round(bytes / divisor).toString(10)} ${labels[Math.min(labels.length - 1, i)]}`
}

export async function* decodeStreamLines(reader: ReadableStreamDefaultReader<Uint8Array>) {
  let buffer = ""

  // eslint-disable-next-line @typescript-eslint/no-unnecessary-condition
  while (true) {
    const { value, done } = await reader.read()
    if (done) break

    buffer += new TextDecoder().decode(value, { stream: true })
    const lines = buffer.split("\n")
    buffer = lines.pop() ?? "" // Keep the last incomplete line in the buffer

    for (const line of lines) {
      yield line.trim()
    }
  }

  if (buffer) {
    yield buffer.trim() // Yield the remaining line
  }
}

export const groupedSort = (rowA: Row<ProjectTableRow>, rowB: Row<ProjectTableRow>, columnId: string) => {
  // If the column is a date, we want to invert the sort order
  let sortFn = sortingFns.alphanumeric
  if (columnId === "usedAt" || columnId === "createdAt") {
    const tmp = rowA
    rowA = rowB
    rowB = tmp
    sortFn = sortingFns.datetime
  }
  const a = sortValue(rowA, columnId, sortFn)
  const b = sortValue(rowB, columnId, sortFn)

  if (a.getValue(columnId) === undefined) {
    return -1
  } else if (b.getValue(columnId) === undefined) {
    return 1
  } else {
    return sortFn(a, b, columnId)
  }
}

// eslint-disable-next-line @typescript-eslint/no-explicit-any
export const sortValue = (row: Row<ProjectTableRow>, columnId: string, sortFn: SortingFn<any>) => {
  // Sort the subrows and pick the first once
  if (row.subRows.length) {
    const sortedSubRows = [...row.subRows].sort((a, b) => {
      if (a.getValue(columnId) === undefined) {
        return -1
      } else if (b.getValue(columnId) === undefined) {
        return 1
      } else {
        return sortFn(a, b, columnId)
      }
    })

    return sortedSubRows[0]
  }

  // Fallback to the row itself if no subrows
  return row
}
