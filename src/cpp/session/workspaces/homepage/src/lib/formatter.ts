export function prettifyName(p: string) {
  return p.replace(/[-_]/g, " ").replace(/(^|\s)\S/g, (t: string) => t.toUpperCase())
}
