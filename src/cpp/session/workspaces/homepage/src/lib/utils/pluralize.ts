export function pluralize(count: number, singular: string, plural?: string): string {
  if (count === 1) {
    return singular
  }

  if (plural) {
    return plural
  }

  return `${singular}s`
}
