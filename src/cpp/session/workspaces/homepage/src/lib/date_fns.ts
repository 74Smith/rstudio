const ONE_MINUTE_MS = 1000 * 60
const ONE_HOUR_MS = ONE_MINUTE_MS * 60
const ONE_DAY_MS = ONE_HOUR_MS * 24

export const formatRelativeDate = (date: number): string => {
  const now = new Date()
  const diffInMs = now.getTime() - date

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
