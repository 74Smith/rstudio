interface DiagnosticsInterface {
  enabled: boolean
  enable(): void
  disable(): void
  log(category: string, message: string, data?: Record<string, unknown>): void
}

function formatTimestamp(): string {
  const now = new Date()
  return (
    now.toLocaleTimeString("en-US", {
      hour12: false,
      hour: "2-digit",
      minute: "2-digit",
      second: "2-digit"
    }) +
    "." +
    now.getMilliseconds().toString().padStart(3, "0")
  )
}

function formatData(data?: Record<string, unknown>): string {
  if (!data) return ""
  return Object.entries(data)
    .map(([key, value]) => `${key}=${JSON.stringify(value)}`)
    .join(" ")
}

class Diagnostics implements DiagnosticsInterface {
  private _enabled = false

  get enabled(): boolean {
    return this._enabled
  }

  set enabled(value: boolean) {
    this._enabled = value
    if (value) {
      sessionStorage.setItem("diagnostics-enabled", "true")
    } else {
      sessionStorage.removeItem("diagnostics-enabled")
    }
  }

  constructor() {
    this._enabled = sessionStorage.getItem("diagnostics-enabled") === "true"
  }

  enable(): void {
    this.enabled = true
    console.log("Enhanced diagnostics enabled. Detailed logging will be shown.")
  }

  disable(): void {
    this.enabled = false
    console.log("Enhanced diagnostics disabled.")
  }

  log(category: string, message: string, data?: Record<string, unknown>): void {
    if (!this._enabled) return

    const timestamp = formatTimestamp()
    const dataStr = formatData(data)
    const fullMessage = dataStr ? `${message} ${dataStr}` : message

    console.log(`%c[Diag ${timestamp}]`, `${category}:`, fullMessage)
  }
}

export const diagnostics = new Diagnostics()

export type { DiagnosticsInterface }
