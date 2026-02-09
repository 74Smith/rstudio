import { useMemo } from "react"
import { TooltipProvider } from "@radix-ui/react-tooltip"
import { MessageSquareWarningIcon } from "lucide-react"
import { useLauncherStore, useLaunchSpec } from "./launcher_store"
import { getAvailableImages, getPlacementConstraints, getResourceLimits } from "./utils"
import { PlacementConstraints } from "./placement_constraints"
import { ResourceLimits } from "./resource_limits"
import { ImageSelection } from "./image_selection"
import { QueueSelection } from "./queue_selection"
import { type Workbench } from "@/lib/workbenches"
import type { ZodCluster, ZodGetInfoResult } from "@/lib/api/launcher_schemas"
import { Label } from "@/components/ui/label"
import { Select, SelectContent, SelectGroup, SelectItem, SelectTrigger, SelectValue } from "@/components/ui/select"
import { Tooltip, TooltipContent, TooltipTrigger } from "@/components/ui/tooltip"
import { Button } from "@/components/ui/button"
import { Separator } from "@/components/ui/separator"
import { Collapsible, CollapsibleContent } from "@/components/ui/collapsible"
import { prettifyName } from "@/lib/formatter"

export interface ClusterOptionsProps {
  launcherInfo: ZodGetInfoResult
  workbench: Workbench
  cluster: ZodCluster
  profileName?: string
  showAdvanced?: boolean
}

export function ClusterOptions({
  launcherInfo,
  workbench,
  cluster,
  profileName,
  showAdvanced = false
}: ClusterOptionsProps) {
  const spec = useLaunchSpec(launcherInfo, workbench)

  const setImage = useLauncherStore((state) => state.setImage)
  const setQueue = useLauncherStore((state) => state.setQueue)
  const setProfile = useLauncherStore((state) => state.setProfile)

  const profile = cluster.resourceProfiles.find((profile) => profile.name === profileName)

  const placementConstraints = getPlacementConstraints(cluster)
  const resourceLimits = getResourceLimits(cluster)

  const hasOptions = placementConstraints.length + resourceLimits.length > 0

  const profileSelectionVisible = cluster.resourceProfiles.length > 1
  const isCustom = !profileSelectionVisible || profileName === "custom"

  const showImage = useMemo(() => {
    const availableImages = getAvailableImages(workbench, cluster)
    return (
      cluster.supportsContainers && (!!availableImages.length || cluster.allowUnknownImages || !!cluster.defaultImage)
    )
  }, [cluster, workbench])

  const showQueue = cluster.queues.length > 0

  return !hasOptions ? null : (
    <>
      {showQueue && <QueueSelection queue={spec.queues[0]} onSetQueue={setQueue} cluster={cluster} />}
      {showImage && (
        <ImageSelection
          image={spec.container_image}
          onSetImage={setImage}
          launcherInfo={launcherInfo}
          workbench={workbench}
          cluster={cluster}
        />
      )}
      {profileSelectionVisible && (
        <>
          <Label htmlFor="rstudio_label_resource_profile" className="mb-2">
            Resource Profile
          </Label>
          <TooltipProvider>
            <Select
              onValueChange={(value) => {
                setProfile(value)
              }}
              value={profileName ?? ""}
            >
              <SelectTrigger id="rstudio_label_resource_profile" className="mb-0 w-full">
                <SelectValue placeholder="Select a resource profile" />
              </SelectTrigger>
              <SelectContent>
                <SelectGroup>
                  {cluster.resourceProfiles.map((profile) => (
                    <SelectItem disabled={!!profile.validationErrors.length} key={profile.name} value={profile.name}>
                      {profile.displayName === profile.name
                        ? prettifyName(profile.displayName ?? profile.name)
                        : (profile.displayName ?? profile.name)}
                      {profile.validationErrors.length > 0 && (
                        <Tooltip>
                          <TooltipTrigger asChild>
                            <Button
                              variant="outline"
                              className="pointer-events-auto size-6 rounded-full"
                              aria-label="Show profile validation errors"
                            >
                              <MessageSquareWarningIcon className="text-red-500" />
                            </Button>
                          </TooltipTrigger>
                          <TooltipContent>
                            <div className="flex flex-col">
                              <div className="mb-1 font-bold">Profile is disabled due to an invalid setting</div>
                              {profile.validationErrors.map((error, index) => (
                                <div key={index}>{error}</div>
                              ))}
                              <div className="mt-2">
                                Contact your admin to update the profile and redeploy Launcher to resolve the issue.
                              </div>
                            </div>
                          </TooltipContent>
                        </Tooltip>
                      )}
                    </SelectItem>
                  ))}
                </SelectGroup>
              </SelectContent>
            </Select>
          </TooltipProvider>
        </>
      )}
      <Collapsible open={showAdvanced}>
        <CollapsibleContent variant="animated" id="workbench-cluster-advanced-options">
          {launcherInfo.clusters.length > 1 && <Separator className="my-2" />}
          <div className="grid grid-cols-[repeat(auto-fill,minmax(30ch,1fr))] gap-3">
            <ResourceLimits limits={spec.resource_limits} disabled={!isCustom} />
            <PlacementConstraints constraints={spec.placement_constraints} disabled={!isCustom} profile={profile} />
          </div>
        </CollapsibleContent>
      </Collapsible>
    </>
  )
}
