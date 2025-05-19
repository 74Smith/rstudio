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
