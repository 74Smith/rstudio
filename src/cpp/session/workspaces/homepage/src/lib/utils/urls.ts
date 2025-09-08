/**
 * Build a URL for the licenses documentation based on the version.
 *
 * @param version string in the form "2025.07.999-dev+999.pro9"
 * @returns a versioned URL
 */
export const docUrlWorkbenchLicenses = (version: string) => {
  const path = version.split(/[-+]/)[0]
  return `https://docs.posit.co/ide/server-pro/${path}/licenses`
}
