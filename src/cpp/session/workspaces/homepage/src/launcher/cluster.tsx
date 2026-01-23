import { ChevronDownIcon } from "lucide-react"
import { ClusterList } from "./cluster_list"
import { ClusterOptions } from "./cluster_options"
import { useLaunchSpec } from "./launcher_store"
import { Card, CardAction, CardContent, CardHeader, CardTitle } from "@/components/ui/card"
import type { ZodCluster, ZodGetInfoResult } from "@/lib/api/launcher_schemas"
import type { Workbench } from "@/lib/workbenches"
import { useSettingsStore } from "@/lib/settings"
import { cn } from "@/lib/utils"

export function Cluster({
  launcherInfo,
  workbench,
  cluster
}: {
  launcherInfo: ZodGetInfoResult
  workbench: Workbench
  cluster?: ZodCluster
}) {
  const { resource_profile: profileName } = useLaunchSpec(launcherInfo, workbench)

  const launcherShowAdvanced = useSettingsStore((state) => state.launcherShowAdvanced)
  const setLauncherShowAdvanced = useSettingsStore((state) => state.setLauncherShowAdvanced)

  const profileSelectionVisible = (cluster?.resourceProfiles.length ?? 0) > 1
  const isCustom = !profileSelectionVisible || profileName === "custom"

  const showAdvanced = launcherShowAdvanced || isCustom

  return (
    <Card className="gap-4 py-4">
      <CardHeader className="px-4">
        <CardTitle>Environment</CardTitle>
        <CardAction
          className={cn("cursor-pointer", isCustom && "pointer-events-none opacity-50")}
          aria-disabled={isCustom}
          aria-expanded={showAdvanced}
          aria-controls="workbench-cluster-advanced-options"
          onClick={() => {
            if (isCustom) {
              return
            }
            setLauncherShowAdvanced(!launcherShowAdvanced)
          }}
        >
          <ChevronDownIcon className={cn("transition-transform", showAdvanced && "rotate-180")} />
        </CardAction>
      </CardHeader>
      <CardContent className="space-y-2 px-4">
        <ClusterList launcherInfo={launcherInfo} workbench={workbench} cluster={cluster} />
        {cluster && (
          <ClusterOptions
            launcherInfo={launcherInfo}
            workbench={workbench}
            cluster={cluster}
            profileName={profileName}
            showAdvanced={showAdvanced}
          />
        )}
      </CardContent>
    </Card>
  )
}
