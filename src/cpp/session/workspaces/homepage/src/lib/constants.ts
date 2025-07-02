import { env } from "@/env"

export const ONE_MINUTE_MS = 1000 * 60
export const ONE_HOUR_MS = ONE_MINUTE_MS * 60
export const ONE_DAY_MS = ONE_HOUR_MS * 24

export const MAX_JOB_OUTPUT_SIZE = env.PUBLIC_MAX_JOB_OUTPUT_SIZE
