import { docUrlWorkbenchLicenses } from "@/lib/utils/urls"

export const Footer = ({
  debugBuild,
  copyrightYear,
  commit,
  version,
  releaseName
}: {
  debugBuild: boolean
  copyrightYear: string
  commit: string
  version: string
  releaseName: string
}) => {
  const shortCommit = commit.slice(0, 8)
  return (
    <div className="flex w-full flex-col justify-between gap-4 px-8 py-4 sm:flex-row">
      <div>
        Posit Workbench {version}, “{releaseName}” ({shortCommit}){debugBuild && <span> - DEBUG</span>}.
      </div>
      <div>
        <a href="https://posit.co">&copy; 2009 &ndash; {copyrightYear} Posit Software, PBC</a>
        <span>&nbsp;|&nbsp;</span>
        <a href={docUrlWorkbenchLicenses(version)}>Licenses</a>
      </div>
    </div>
  )
}
