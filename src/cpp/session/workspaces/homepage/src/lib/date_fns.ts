const ONE_MINUTE_MS = 1000 * 60
const ONE_HOUR_MS = ONE_MINUTE_MS * 60
const ONE_DAY_MS = ONE_HOUR_MS * 24

/**
 * Format a date as a relative time string, e.g. "just now", "5 minutes ago", "2 hours ago", etc.
 *
 * @param date - The date to format, in milliseconds since the epoch.
 * @param now - The current date, defaults to the current time if not provided. Useful for testing.
 */
export const formatRelativeDate = (date: number, now: number = new Date().getTime()): string => {
  const diffInMs = now - date

  if (diffInMs < ONE_MINUTE_MS) {
    return "just now"
  } else if (diffInMs < ONE_HOUR_MS) {
    const minutes = Math.floor(diffInMs / ONE_MINUTE_MS)
    return `${minutes.toFixed(0)} minute${minutes > 1 ? "s" : ""} ago`
  } else if (diffInMs < ONE_DAY_MS) {
    const hours = Math.floor(diffInMs / ONE_HOUR_MS)
    return `${hours.toFixed(0)} hour${hours > 1 ? "s" : ""} ago`
  } else {
    const days = Math.floor(diffInMs / ONE_DAY_MS)
    return `${days.toFixed(0)} day${days > 1 ? "s" : ""} ago`
  }
}

export const formatDate = (date: number): string => {
  return new Date(date).toLocaleString()
}

export const formatDuration = (durationMs: number): string => {
  if (durationMs < 0) {
    return "00:00:00"
  }

  if (durationMs) {
    const totalSeconds = Math.floor(durationMs / 1000)
    const hours = Math.floor(totalSeconds / 3600)
    const minutes = Math.floor((totalSeconds % 3600) / 60)
    const seconds = totalSeconds % 60

    // Format as hh:mm:ss
    return `${String(hours).padStart(2, "0")}:${String(minutes).padStart(2, "0")}:${String(seconds).padStart(2, "0")}`
  } else {
    return "00:00:00"
  }
}

export const formatExpiration = (remaining: number): string => {
  if (remaining <= 0) {
    return "now"
  }
  if (remaining < ONE_MINUTE_MS) {
    // less than a minute: display seconds
    return `${Math.floor(remaining / 1000).toString(10)}s`
  }
  if (remaining < ONE_HOUR_MS) {
    // less than an hour: display minutes
    return `${Math.floor(remaining / ONE_MINUTE_MS).toString(10)}m`
  }
  if (remaining < ONE_DAY_MS) {
    // less than a day: display hours
    return `${Math.floor(remaining / ONE_HOUR_MS).toString(10)}h`
  }

  // display days
  return `${Math.floor(remaining / ONE_DAY_MS).toString(10)}d`
}
