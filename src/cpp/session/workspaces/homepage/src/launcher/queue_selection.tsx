import { useContext, useEffect, useState } from "react"
import { LauncherContext } from "./launcher_context"
import { Select, SelectTrigger, SelectValue, SelectContent, SelectGroup, SelectItem } from "@/components/ui/select"
import { Label } from "@/components/ui/label"
import { isDefined } from "@/lib/utils"

export interface QueueSelectionProps {
  queue?: string
  defaultQueue?: string
  queues: string[]
  disabled?: boolean
}

export function QueueSelection({ queue: propQueue, queues: propQueues, defaultQueue, disabled }: QueueSelectionProps) {
  const id = "rstudio_label_queue"

  const launcherClient = useContext(LauncherContext)

  const [queue, setQueue] = useState(propQueue ?? defaultQueue)
  const [queues, setQueues] = useState(propQueues)

  useEffect(() => {
    setQueue(propQueue)
  }, [propQueue])

  useEffect(() => {
    if (!defaultQueue) {
      setQueues(propQueues)
      return
    }

    // move (default) up to the first in the list
    const queues = [...propQueues]
    const indexOf = queues.indexOf(defaultQueue)
    if (indexOf === -1) {
      return
    }
    queues.splice(indexOf, 1)
    queues.unshift(defaultQueue)
    setQueues(queues)
  }, [propQueues, defaultQueue])

  const onInput = (value: string) => {
    launcherClient.updateLaunchSpec({ queues: [value] })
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
