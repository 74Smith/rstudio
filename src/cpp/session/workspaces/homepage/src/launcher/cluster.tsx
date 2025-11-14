import { ClusterList } from "./cluster_list"
import { ClusterOptions } from "./cluster_options"
import { Card, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import type { Cluster, LaunchSpec } from "@/lib/api/launcher_types"

export function Cluster({ spec }: { spec: Pick<LaunchSpec, "cluster"> }) {
  return (
    <Card className="gap-4 py-4">
      <CardHeader className="px-4">
        <CardTitle>Environment</CardTitle>
      </CardHeader>
      <CardContent className="space-y-3 px-4">
        <ClusterList />
        {spec.cluster && <ClusterOptions clusterName={spec.cluster} />}
      </CardContent>
    </Card>
  )
}
