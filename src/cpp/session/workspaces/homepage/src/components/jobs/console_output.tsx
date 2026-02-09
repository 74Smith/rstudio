import { ListEndIcon, OctagonXIcon } from "lucide-react"
import { Button } from "../ui/button"
import type { ZodJobOutput } from "@/lib/api/schemas"
import { cn, formatSize } from "@/lib/utils"
import { LoadingSpinner } from "@/components/icons/loading_spinner"
import { MAX_JOB_OUTPUT_SIZE } from "@/lib/constants"

export interface ConsoleOutputProps {
  entries?: ZodJobOutput[]
  pending?: boolean
  fetching?: boolean
  error?: boolean
  className?: string
}

export function ConsoleOutput({ entries, pending, error, fetching = false }: ConsoleOutputProps) {
  const blank = (entries ?? []).map((entries) => entries.output).reduce((acc, entry) => acc + entry.length, 0) === 0

  return (
    <div className="shadow-sm">
      <div className="relative rounded-sm border bg-background p-2 text-sm" id="job-logs">
        <Button
          variant="ghost"
          title="Scroll to bottom"
          aria-label="Scroll to bottom"
          className="absolute top-1 right-1 size-8 p-1"
          onClick={() => {
            document.documentElement.scrollTop = document.documentElement.scrollHeight
          }}
        >
          <ListEndIcon />
        </Button>
        {pending && <div className="text-muted-foreground">Loading output...</div>}
        {error && <div className="text-destructive">Error loading output</div>}
        {!pending && !error && blank && <div className="text-muted-foreground">No output</div>}
        {entries?.map((entry, index) => (
          <div key={index} className={cn(entry.outputType === "stderr" && "text-destructive")}>
            <pre className="text-wrap">{entry.output}</pre>
            {entry.truncated && (
              <div id="job-output-truncated" className="mt-2 flex items-center gap-2 opacity-70 high-c:opacity-100">
                <OctagonXIcon className="size-5" />
                <pre>Output limit ({formatSize(MAX_JOB_OUTPUT_SIZE)}) has been reached</pre>
              </div>
            )}
          </div>
        ))}
        {fetching && <LoadingSpinner />}
      </div>
    </div>
  )
}
