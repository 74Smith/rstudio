import { useLauncherStore } from "./launcher_store"
import { getAvailableClusters } from "./utils"
import { Select, SelectTrigger, SelectValue, SelectContent, SelectGroup, SelectItem } from "@/components/ui/select"
import { Label } from "@/components/ui/label"
import type { ZodCluster, ZodGetInfoResult } from "@/lib/api/launcher_schemas"
import type { Workbench } from "@/lib/workbenches"

export function ClusterList({
  launcherInfo,
  workbench,
  cluster
}: {
  launcherInfo: ZodGetInfoResult
  workbench: Workbench
  cluster?: ZodCluster
}) {
  const clusters = getAvailableClusters(launcherInfo, workbench)

  const setCluster = useLauncherStore((state) => state.setCluster)

  return clusters.length <= 1 ? null : (
    <div>
      <Label className="mb-2" htmlFor="rstudio_label_cluster">
        Cluster
      </Label>
      <Select value={cluster?.name ?? ""} onValueChange={setCluster}>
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
