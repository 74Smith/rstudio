import { ListEndIcon } from "lucide-react"
import { Button } from "../ui/button"
import type { ZodJobOutput } from "@/lib/api/schemas"
import { cn } from "@/lib/utils"
import { LoadingSpinner } from "@/components/icons/loading_spinner"

export interface ConsoleOutputProps {
  entries?: ZodJobOutput[]
  pending?: boolean
  fetching?: boolean
  error?: boolean
  className?: string
}

export function ConsoleOutput({ entries, pending, error, fetching = false, className }: ConsoleOutputProps) {
  const blank = (entries ?? []).map((entries) => entries.output).reduce((acc, entry) => acc + entry.length, 0) === 0

  return (
    <div className={className}>
      <h2 className="mb-2 text-foreground/80">Output</h2>
      <div className="relative rounded-sm border border-primary p-2 text-sm">
        <Button
          variant="ghost"
          title="Scroll to bottom"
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
          </div>
        ))}
        {fetching && <LoadingSpinner />}
      </div>
    </div>
  )
}
