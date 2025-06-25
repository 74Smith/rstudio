import type { ZodJobResources } from "@/lib/api/schemas"
import { cn, formatSize } from "@/lib/utils"

export interface JobResourceReadoutProps extends Partial<ZodJobResources> {
  pending?: boolean
  error?: boolean
  className?: string
}

export function JobResourceReadout({
  cpuTime = 0,
  cpuPercent = 0,
  virtualMemory = 0,
  residentMemory = 0,
  pending,
  error,
  className
}: JobResourceReadoutProps) {
  return (
    <div className={className}>
      <h2 className="mb-2 text-foreground/80">Resource Usage</h2>
      {error ? (
        <div className="text-destructive">Error loading resources</div>
      ) : (
        <div className={cn("flex justify-stretch gap-2", pending && "animate-pulse")}>
          <ReadoutCard label="CPU" value={!pending && `${cpuPercent.toFixed(2)}% (${cpuTime.toFixed(2)}s)`}>
            <svg className="block size-5 stroke-current" strokeLinecap="round" viewBox="0 0 24 24">
              <circle cx="12" cy="12" r="10" fill="none" strokeWidth="3" pathLength="100" strokeOpacity=".3" />
              <circle
                cx="12"
                cy="12"
                r="10"
                fill="none"
                strokeWidth="3"
                pathLength="100"
                strokeOpacity={pending ? "0" : "1"}
                style={{
                  strokeDasharray: `${cpuPercent.toString(10)} ${(100 - cpuPercent).toString(10)}`,
                  strokeDashoffset: "-25",
                  transition: "stroke-dasharray 300ms var(--ease-out)"
                }}
              />
            </svg>
          </ReadoutCard>
          <ReadoutCard label="Memory(res)" value={!pending && formatSize(residentMemory * 1024 * 1024, 2)} />
          <ReadoutCard label="Memory(virt)" value={!pending && formatSize(virtualMemory * 1024 * 1024, 2)} />
        </div>
      )}
    </div>
  )
}

function ReadoutCard({
  label,
  value,
  children
}: {
  label: string
  value?: React.ReactNode
  children?: React.ReactNode
}) {
  return (
    <div className="flex flex-1 items-center justify-center gap-2 rounded-md bg-muted px-4 py-2 text-sm lg:text-base">
      <pre>{label}</pre>
      {children}
      <pre>{value}</pre>
    </div>
  )
}
