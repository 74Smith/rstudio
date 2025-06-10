export const ONE_MINUTE_MS = 1000 * 60
export const ONE_HOUR_MS = ONE_MINUTE_MS * 60
export const ONE_DAY_MS = ONE_HOUR_MS * 24

// this is the only way I found to hack around tanstack router's apparent requirement to erase the entire URL
// as soon as the model loads in and it routes to the projects page
//
// cache the window's href immediately, before the router modifies the URL
// this allows fetch to work without breaking on relative URLS
//
// we have to rely on this because we can't hard-code an environment variable for it
export const ROOT = window.workbench?.root ?? window.location.href
