import { useContext, useEffect, useState } from "react"
import { LauncherContext } from "./launcher_context"
import { Workbenches } from "@/lib/workbenches"
import type { LaunchSpec } from "@/lib/api/launcher_types"
import { Select, SelectTrigger, SelectValue, SelectContent, SelectGroup, SelectItem } from "@/components/ui/select"
import { Label } from "@/components/ui/label"

export function ClusterList() {
  const launcherClient = useContext(LauncherContext)

  const [clusters, setClusters] = useState(launcherClient.getAvailableClusters())
  const [cluster, setCluster] = useState(launcherClient.spec.cluster)

  useEffect(() => {
    const onSpecUpdated = (spec: LaunchSpec) => {
      setCluster(spec.cluster)
    }

    const onSetWorkbench = (workbench: (typeof Workbenches)[number]) => {
      setClusters(launcherClient.getAvailableClusters(workbench))
    }

    launcherClient.on("spec-updated", onSpecUpdated)
    launcherClient.on("set-workbench", onSetWorkbench)
    return () => {
      launcherClient.off("spec-updated", onSpecUpdated)
      launcherClient.off("set-workbench", onSetWorkbench)
    }
  }, [launcherClient])

  return clusters.length <= 1 ? null : (
    <div>
      <Label htmlFor="rstudio_label_cluster" className="mb-2">
        Cluster
      </Label>
      <Select
        value={cluster}
        onValueChange={(value) => {
          launcherClient.setCluster(value)
        }}
      >
        <SelectTrigger id="rstudio_label_cluster" className="w-full">
          <SelectValue placeholder="Select a cluster" />
        </SelectTrigger>
        <SelectContent>
          <SelectGroup>
            {clusters.map((cluster, index) => (
              <SelectItem key={`${cluster.name}-${index.toString(10)}`} value={cluster.name}>
                {cluster.name}
              </SelectItem>
            ))}
          </SelectGroup>
        </SelectContent>
      </Select>
    </div>
  )
}
