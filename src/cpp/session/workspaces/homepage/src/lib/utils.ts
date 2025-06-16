import { clsx, type ClassValue } from "clsx"
import { twMerge } from "tailwind-merge"

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

export function isDefined<T>(value: T | undefined): value is T {
  return value !== undefined
}

export function isTruthy<T>(value: T | undefined): value is T {
  return Boolean(value)
}

export function formatSize(bytes: number) {
  const labels = ["B", "KB", "MB", "GB", "TB", "PB"]
  let i = 0
  let divisor = 1
  for (; bytes / divisor >= 1024 && i < labels.length; i++) {
    divisor *= 1024
  }
  return `${Math.round(bytes / divisor).toString(10)} ${labels[Math.min(labels.length - 1, i)]}`
}
