export const isSessionTerminal = (status: string): boolean => {
  return !["resume", "resuming", "launch", "launching", "starting", "pending", "running"].includes(status)
}
