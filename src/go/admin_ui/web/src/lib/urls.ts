/**
 * Build a URL for the given path
 *
 * @returns the URL for the given path
 */
export function fullURL(path = "", hostname = host()): URL {
  return new URL(path, hostname)
}

function host(fallback = "/") {
  if (import.meta.env.DEV) {
    return "http://localhost:3000"
  }

  return fallback
}
