/*
 * splits up a list of command line flag + value arguments into an array of arg-value pairs
 * all arguments will make it into the output one way or another
 * this doesn't associate multiple values with a single flag
 * values without a flag or flags without a value are just considered an "arg'
 */
export function parseArgs(args: string[]): { arg: string; value?: string }[] {
  const result: { arg: string; value?: string }[] = []

  for (let a = 0; a < args.length; a++) {
    const current = args[a]
    const next = args.at(a + 1)

    if (current.startsWith("-") && !next?.startsWith("-")) {
      result.push({
        arg: current,
        value: next
      })
      a++ // Skip the next argument since it's the value for the current arg
    } else {
      result.push({
        arg: current
      })
    }
  }

  return result
}
