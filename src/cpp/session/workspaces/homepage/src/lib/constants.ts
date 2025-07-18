import { env } from "@/env"

export const ONE_MINUTE_MS = 1000 * 60
export const ONE_HOUR_MS = ONE_MINUTE_MS * 60
export const ONE_DAY_MS = ONE_HOUR_MS * 24
export const ONE_WEEK_MS = ONE_DAY_MS * 7

export const MAX_JOB_OUTPUT_SIZE = env.PUBLIC_MAX_JOB_OUTPUT_SIZE

export const CLEAR_VSCODE_DB_ON_LOGOUT = "clear-vscode-db-on-logout"
export const CLEAR_POSITRON_DB_ON_LOGOUT = "clear-positron-db-on-logout"
