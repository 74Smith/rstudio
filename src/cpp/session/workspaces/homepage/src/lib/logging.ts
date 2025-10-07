const commonStyle = (str = "") => `${str ? `${str}; ` : ""}font-weight:bold; padding:3px; border-radius:5px`

export const logLevels = ["debug", "info", "log", "warn", "error", "off"] as const

export type LogLevel = (typeof logLevels)[number]

const levelMap = new Map<LogLevel, number>(logLevels.map((level, index) => [level, index]))

const levelSym = Symbol("log level")

export class Log {
  [levelSym] = "log" as LogLevel

  set level(level: string) {
    const l = level as LogLevel
    // typescript would prevent issues with this,
    // but this interface is exposed to regular people, so it needs to be enforced
    if (!levelMap.has(l)) {
      throw new TypeError(`invalid log level. Level must be one of [${logLevels.join(", ")}]`)
    }
    this[levelSym] = l
    this.store(l)
  }

  get level() {
    return log[levelSym]
  }

  // interface for externally storing the log level if desired
  // such as in the local store or session store
  store(_level: LogLevel) {
    return
  }

  constructor(defaultLevel: unknown = "log", store?: (level: LogLevel) => void) {
    if (typeof defaultLevel === "string" && levelMap.has(defaultLevel as LogLevel)) {
      this.level = defaultLevel as LogLevel
    }
    if (store) {
      this.store = store
    }
  }

  debug(...args: unknown[]) {
    if ((levelMap.get(this[levelSym]) ?? -1) > 0) {
      return
    }
    console.log("%c[debug]", commonStyle("background-color:#00CCAA40"), ...args)
  }

  info(...args: unknown[]) {
    if ((levelMap.get(this[levelSym]) ?? -1) > 1) {
      return
    }
    console.log("%c[info]", commonStyle("background-color:#4040FF40"), ...args)
  }

  log(...args: unknown[]) {
    if ((levelMap.get(this[levelSym]) ?? -1) > 2) {
      return
    }
    console.log("%c[log]", commonStyle(), ...args)
  }

  warn(...args: unknown[]) {
    if ((levelMap.get(this[levelSym]) ?? -1) > 3) {
      return
    }
    console.warn("%c[warn]", commonStyle("background-color:#FFFF0040"), ...args)
  }

  error(...args: unknown[]) {
    if ((levelMap.get(this[levelSym]) ?? -1) > 4) {
      return
    }
    console.error("%c[error]", commonStyle("background-color:$FF000040"), ...args)
  }
}

export const log = new Log()
