import { useMemo } from "react"
import { getDefaultQueue } from "./utils"
import { Select, SelectTrigger, SelectValue, SelectContent, SelectGroup, SelectItem } from "@/components/ui/select"
import { Label } from "@/components/ui/label"
import { isDefined } from "@/lib/utils"
import type { ZodCluster } from "@/lib/api/launcher_schemas"

export interface QueueSelectionProps {
  queue: string
  onSetQueue: (queue: string) => void
  cluster: ZodCluster
  disabled?: boolean
}

export function QueueSelection({ queue, onSetQueue, cluster, disabled }: QueueSelectionProps) {
  const id = "rstudio_label_queue"

  const defaultQueue = getDefaultQueue(cluster)

  const queues = useMemo(() => {
    const queues = cluster.queues

    // move the default queue to the top
    if (defaultQueue) {
      const index = queues.indexOf(defaultQueue)
      if (index > 0) {
        queues.splice(index, 1)
        queues.unshift(defaultQueue)
      }
    }

    return queues
  }, [cluster, defaultQueue])

  const onInput = (value: string) => {
    onSetQueue(value)
  }

  return (
    <>
      <Label htmlFor={id} className="mb-2">
        Queue
      </Label>
      {!(queues.length && !disabled) ? (
        <div>{queue /* TODO: add tw classes, make it look like the select input */}</div>
      ) : (
        <div className="center flex">
          <Select value={queue} onValueChange={onInput}>
            <SelectTrigger id={id} style={{ flex: 1 }}>
              <SelectValue placeholder="Select a queue" />
            </SelectTrigger>
            <SelectContent>
              <SelectGroup>
                {queues.filter(isDefined).map((queue) => (
                  <SelectItem key={queue} value={queue}>
                    {queue + (queue === defaultQueue ? " (default)" : "")}
                  </SelectItem>
                ))}
              </SelectGroup>
            </SelectContent>
          </Select>
        </div>
      )}
    </>
  )
}
