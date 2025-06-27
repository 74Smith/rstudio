import { LoadingSpinner } from "@/components/icons/loading_spinner"
import { toast } from "@/components/toasts/toast"
import { Button } from "@/components/ui/button"
import { Tabs, TabsContent, TabsList, TabsTrigger } from "@/components/ui/tabs"
import { useAuditedJobDetails } from "@/lib/api/queries"
import type { ZodAuditingDetails } from "@/lib/api/schemas"
import { CheckIcon, DownloadIcon, XIcon } from "lucide-react"
import { Card } from "../ui/card"
import { useDownloadAuditedJobDetails } from "@/lib/api/mutations"

export interface AuditedJobDetailsViewProps {
  jobId: string
  className?: string
}

export function AuditedJobDetailsView({ jobId, className }: AuditedJobDetailsViewProps) {
  const { data: details, isPending, isError } = useAuditedJobDetails(jobId)

  if (isPending) {
    return <div>Loading audited job details...</div>
  }

  if (isError) {
    return <div>Error loading audited job details</div>
  }

  return <AuditedJobDetails jobId={jobId} {...details} className={className} />
}

export interface AuditedJobDetailsProps extends ZodAuditingDetails {
  jobId: string
  className?: string
}

export function AuditedJobDetails({ jobId, className, environment, script_output }: AuditedJobDetailsProps) {
  const { mutateAsync: download, isPending } = useDownloadAuditedJobDetails(jobId)

  const onDownload = async () => {
    try {
      await download()
    } catch (_error) {
      toast(
        {
          title: "Download Failed",
          description: "An error occurred while downloading the audited job details."
        },
        { duration: 5_000 }
      )
    }
  }

  const labelClass = "text-foreground/80"
  const preClass = "whitespace-pre-wrap break-all"
  const layoutClass = "grid max-h-[35vh] grid-cols-[max-content_1fr] gap-y-3 overflow-x-hidden overflow-y-auto p-4 pt-2"
  const rowClass = "grid col-span-full grid-cols-subgrid gap-x-6"

  const os = environment?.summary.os
  const pyEnv = environment?.summary.python_environment
  const rEnv = environment?.summary.r_environment
  const signing = script_output.signing

  return (
    <div className={className}>
      <h2 className="my-2 flex items-center gap-2 text-foreground/80">
        Audit Details
        <Button
          disabled={isPending}
          id="download-audit-details"
          title="Download Audit Details"
          variant="secondary"
          size="sm"
          onClick={onDownload}
        >
          {isPending ? <LoadingSpinner /> : <DownloadIcon />}
          Download
        </Button>
      </h2>
      <Card className="p-2 text-sm lg:text-base">
        <Tabs defaultValue="signature">
          <TabsList className="w-full">
            {signing && <TabsTrigger value="signature">Digital Signature</TabsTrigger>}
            {os && <TabsTrigger value="system">System</TabsTrigger>}
            {pyEnv?.version && <TabsTrigger value="py_env">Python Environment</TabsTrigger>}
            {rEnv?.version && <TabsTrigger value="r_env">R Environment</TabsTrigger>}
          </TabsList>
          {signing && (
            <TabsContent className={layoutClass} value="signature">
              <div id="audit-signature-verified" tabIndex={0} className={rowClass}>
                <label className={labelClass}>Verified</label>
                <div className="flex items-center gap-2">
                  {signing.verified ? (
                    <>
                      <CheckIcon className="text-positive" />
                      Yes
                    </>
                  ) : (
                    <>
                      <XIcon className="text-destructive" />
                      No
                    </>
                  )}
                </div>
              </div>

              <div id="audit-algo" tabIndex={0} className={rowClass}>
                <label className={labelClass}>Algorithm</label>
                <pre className={preClass}>{signing.algorithm}</pre>
              </div>

              <div id="audit-pubkey-id" tabIndex={0} className={rowClass}>
                <label className={labelClass}>Public Key ID</label>
                <pre className={preClass}>{signing.public_key_id}</pre>
              </div>

              <div id="audit-signature-value" tabIndex={0} className={rowClass}>
                <label className={labelClass}>Signature</label>
                <pre className={preClass}>{signing.signature}</pre>
              </div>

              {signing.verification_error && (
                <div id="audit-verification-error" tabIndex={0} className={rowClass}>
                  <label className={labelClass}>Verification Error</label>
                  <div aria-labelledby="audit-verification-error">{signing.verification_error}</div>
                </div>
              )}
            </TabsContent>
          )}
          {os && (
            <TabsContent className={layoutClass} value="system">
              <div id="sys-os" tabIndex={0} className={rowClass}>
                <label className={labelClass}>OS</label>
                <pre className={preClass}>{os.name}</pre>
              </div>

              <div id="sys-kernel" tabIndex={0} className={rowClass}>
                <label className={labelClass}>Kernel</label>
                <pre className={preClass}>{os.version}</pre>
              </div>

              {os.architecture && (
                <div id="sys-arch" tabIndex={0} className={rowClass}>
                  <label className={labelClass}>Architecture</label>
                  <pre className={preClass}>{os.architecture}</pre>
                </div>
              )}

              {environment.summary.locale && (
                <div id="sys-locale" tabIndex={0} className={rowClass}>
                  <label className={labelClass}>Locale</label>
                  <pre className={preClass}>
                    {environment.summary.locale
                      .split("\n")
                      .filter((line) => line.trim() !== "")
                      .map((line) => line.split("="))
                      .map(([arg, val]) => (
                        <p key={arg}>
                          <span className="text-argument">{arg}</span> = {val}
                        </p>
                      ))}
                  </pre>
                </div>
              )}
            </TabsContent>
          )}
          {rEnv && (
            <TabsContent className={layoutClass} value="r_env">
              <div id="r-env-version" tabIndex={0} className={rowClass}>
                <label className={labelClass}>Version</label>
                <pre className={preClass}>{rEnv.version}</pre>
              </div>

              {rEnv.blas_lib && (
                <div id="r-env-blas" tabIndex={0} className={rowClass}>
                  <label className={labelClass}>BLAS</label>
                  <pre className={preClass}>{rEnv.blas_lib}</pre>
                </div>
              )}

              {rEnv.lapack_lib && (
                <div id="r-env-lapack" tabIndex={0} className={rowClass}>
                  <label className={labelClass}>LAPACK</label>
                  <pre className={preClass}>{rEnv.lapack_lib}</pre>
                </div>
              )}

              {rEnv.lib_paths && (
                <div id="r-env-libs" tabIndex={0} className={rowClass}>
                  <label className={labelClass}>Libraries({rEnv.lib_paths.length})</label>
                  <pre className={preClass}>
                    {rEnv.lib_paths.map((line, index) => (
                      <p key={index}>{line}</p>
                    ))}
                  </pre>
                </div>
              )}

              {rEnv.packages && (
                <div id="r-env-packages" tabIndex={0} className={rowClass}>
                  <label className={labelClass}>Packages({rEnv.packages.length})</label>
                  <pre className={preClass}>
                    {rEnv.packages.map(({ name, version }) => (
                      <p key={name}>
                        <span className="text-argument">{name}</span> = {version}
                      </p>
                    ))}
                  </pre>
                </div>
              )}
            </TabsContent>
          )}
          {pyEnv && (
            <TabsContent className={layoutClass} value="py_env">
              <div id="py-env-version" tabIndex={0} className={rowClass}>
                <label className={labelClass}>Version</label>
                <pre className={preClass}>{pyEnv.version}</pre>
              </div>

              {pyEnv.packages && (
                <div id="py-env-packages" tabIndex={0} className={rowClass}>
                  <label className={labelClass}>Packages({pyEnv.packages.length})</label>
                  <pre className={preClass}>
                    {pyEnv.packages.map(({ name, version }) => (
                      <p key={name}>
                        <span className="text-argument">{name}</span> = {version}
                      </p>
                    ))}
                  </pre>
                </div>
              )}
            </TabsContent>
          )}
        </Tabs>
      </Card>
    </div>
  )
}
