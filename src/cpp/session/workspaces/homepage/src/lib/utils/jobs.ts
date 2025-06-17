import type { ZodJobStatus } from "../api/schemas"

export const isJobTerminal = (status: ZodJobStatus): boolean => {
  return status !== "Running" && status !== "Pending"
}
