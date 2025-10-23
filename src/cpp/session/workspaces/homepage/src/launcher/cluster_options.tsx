import { useContext, useEffect, useMemo, useState } from "react"
import { MessageSquareWarningIcon } from "lucide-react"
import { ResourceLimitField } from "./resource_limit"
import { PlacementConstraintField } from "./placement_constraint"
import { ImageSelection } from "./image_selection"
import { QueueSelection } from "./queue_selection"
import { LauncherContext } from "./launcher_context"
import { idName } from "./launcher_client"
import type { Cluster, InfoResult, LaunchSpec } from "@/lib/api/launcher_types"
import { Positron, VSCode, type Workbench } from "@/lib/workbenches"
import { Select, SelectTrigger, SelectValue, SelectContent, SelectGroup, SelectItem } from "@/components/ui/select"
import { Label } from "@/components/ui/label"
import { TooltipProvider, Tooltip, TooltipTrigger, TooltipContent } from "@/components/ui/tooltip"
import { Button } from "@/components/ui/button"

export interface ClusterOptionsProps {
  clusterName: string
}

export function ClusterOptions({ clusterName }: ClusterOptionsProps) {
  const launcherClient = useContext(LauncherContext)

  const [cluster, setCluster] = useState<Cluster | undefined>(
    (launcherClient.info?.clusters ?? []).find((cluster) => cluster.name === clusterName)
  )
  const [workbench, setWorkbench] = useState<Workbench | undefined>(launcherClient.workbench)
  const [isCustom, setIsCustom] = useState(false)
  const [profileName, setProfileName] = useState("")
  const [memoryValue, setMemoryValue] = useState<string>(() => {
    const memoryLimit = launcherClient.spec.resource_limits.find((limit) => limit.type === "memory")
    return memoryLimit?.value ?? ""
  })

  const profile = launcherClient.getProfile(profileName)

  const hasOptions = useMemo(() => {
    if (!cluster) {
      return false
    }
    if (
      !launcherClient
        .getAvailableClusters()
        .map((cluster) => cluster.name)
        .includes(cluster.name)
    ) {
      return false
    }
    return cluster.resourceLimits?.length ?? cluster.placementConstraints?.length
  }, [cluster, launcherClient])

  const profileSelectionVisible = useMemo(() => {
    if (!cluster) {
      return false
    }
    if (!cluster.resourceProfiles?.length) {
      return false
    }
    if (cluster.resourceProfiles.length === 1 && cluster.resourceProfiles[0].name === "custom") {
      return false
    }
    return true
  }, [cluster])

  const placementConstraints = useMemo<[string, (string | undefined)[]][]>(() => {
    if (!cluster) {
      return []
    }
    const result = Array.from(launcherClient.getPlacementConstraints(cluster, profileName).entries())
    return result
  }, [cluster, launcherClient, profileName])

  const showImage = useMemo(() => {
    if (!cluster) {
      return false
    }
    const availableImages = launcherClient.getAvailableImages(cluster)
    return (
      cluster.supportsContainers && (!!availableImages.length || !!cluster.allowUnknownImages || !!cluster.defaultImage)
    )
  }, [cluster, launcherClient])

  const showMemoryWarning = useMemo(() => {
    if (!memoryValue) {
      return false
    }
    const numericValue = Number(memoryValue)
    return !Number.isNaN(numericValue) && numericValue < 2.5
  }, [memoryValue])

  useEffect(() => {
    if (!cluster) {
      setIsCustom(true)
      return
    }
    setIsCustom(!profileSelectionVisible || profileName === "custom")
  }, [cluster, profileName, profileSelectionVisible])

  useEffect(() => {
    const onInfoUpdated = (info: InfoResult) => {
      setCluster(info.clusters.find((cluster) => cluster.name === clusterName))
    }

    launcherClient.on("info-updated", onInfoUpdated)

    if (launcherClient.info) {
      onInfoUpdated(launcherClient.info)
    }

    return () => {
      launcherClient.off("info-updated", onInfoUpdated)
    }
  }, [launcherClient, clusterName])

  useEffect(() => {
    const onSpecUpdated = (spec: Partial<LaunchSpec>) => {
      if (typeof spec.resource_profile === "string") {
        setProfileName(spec.resource_profile)
      }
      const memoryLimit = spec.resource_limits?.find((limit) => limit.type === "memory")
      setMemoryValue(memoryLimit?.value ?? "")
    }

    const onSetWorkbench = (workbench: Workbench) => {
      setWorkbench(workbench)
    }

    launcherClient.on("spec-updated", onSpecUpdated)
    launcherClient.on("set-workbench", onSetWorkbench)

    onSpecUpdated(launcherClient.spec)

    return () => {
      launcherClient.off("spec-updated", onSpecUpdated)
      launcherClient.off("set-workbench", onSetWorkbench)
    }
  }, [launcherClient])

  return !cluster || !hasOptions ? null : (
    <>
      {!!cluster.queues?.length && (
        <div className="col-span-full" id="rstudio_group_queue">
          <QueueSelection
            queue={launcherClient.spec.queues[0]}
            defaultQueue={cluster.defaultQueue}
            queues={cluster.queues}
            disabled={!isCustom && !!profile?.queue}
          />
        </div>
      )}
      {showImage && (
        <div className="col-span-full" id="rstudio_group_image">
          <ImageSelection cluster={cluster} workbench={workbench} />
        </div>
      )}
      <fieldset className="mt-4" id="rstudio_label_cluster_options">
        <legend className="mb-2 text-xl font-thin">Cluster Options</legend>
        {workbench === Positron && cluster.resourceLimits?.length && showMemoryWarning && (
          <div className="mb-1">
            When selecting a memory amount, use at least 2.5 GB. See{" "}
            <a
              className="text-posit-blue underline"
              href={
                "https://docs.posit.co/ide/server-pro/user/positron/reference/other-resources.html#allocate-sufficient-memory-for-your-positron-pro-session"
              }
              rel="noreferrer"
              target="_blank"
            >
              Allocate sufficient memory for your Positron Pro session
            </a>
            .
          </div>
        )}
        {workbench === VSCode && cluster.resourceLimits?.length && (
          <div className="mb-1 text-amber-700 dark:text-amber-600 high-c:text-amber-300">
            When selecting a memory amount, use at least 4 GB
          </div>
        )}
        <div className="grid grid-cols-[repeat(auto-fill,minmax(30ch,1fr))] gap-3">
          {profileSelectionVisible && (
            <div className="resource-limit full-width col-span-full">
              <Label htmlFor="rstudio_label_resource_profile" className="mb-2">
                Resource Profile
              </Label>
              <Select
                onValueChange={(value) => {
                  launcherClient.setProfile(value)
                }}
                value={profileName}
              >
                <SelectTrigger id="rstudio_label_resource_profile" className="input w-full">
                  <SelectValue placeholder="Select a resource profile" />
                </SelectTrigger>
                <SelectContent>
                  <SelectGroup>
                    {(cluster.resourceProfiles ?? []).map((profile) => (
                      <SelectItem disabled={!!profile.validationErrors?.length} key={profile.name} value={profile.name}>
                        {profile.displayName ?? profile.name}
                        {!!profile.validationErrors?.length && (
                          <TooltipProvider>
                            <Tooltip>
                              <TooltipTrigger asChild>
                                <Button variant="outline" className="pointer-events-auto size-6 rounded-full">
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
                                    Update the profile and redeploy Launcher to resolve the issue.
                                  </div>
                                </div>
                              </TooltipContent>
                            </Tooltip>
                          </TooltipProvider>
                        )}
                      </SelectItem>
                    ))}
                  </SelectGroup>
                </SelectContent>
              </Select>
            </div>
          )}
          {cluster.resourceLimits
            ?.filter((limit) => !["CPU Request", "Memory Request"].includes(limit.type))
            .map((limit) => (
              <div key={limit.type} className="resource-limit" id={`rstudio_group_${idName(limit.type)}`}>
                <ResourceLimitField {...limit} {...launcherClient.getResourceLimit(limit.type)} disabled={!isCustom} />
              </div>
            ))}
          {!!cluster.placementConstraints?.length &&
            placementConstraints
              .toSorted(([a], [b]) => a.localeCompare(b))
              .map(([name, values]) => (
                <div key={name} className="resource-limit" id={`rstudio_group_${idName(name)}`}>
                  <PlacementConstraintField
                    {...launcherClient.getPlacementConstraint(name)}
                    name={name}
                    values={values}
                    disabled={!isCustom && !!profile?.placementConstraints?.find((pc) => pc.name === name)}
                  />
                </div>
              ))}
        </div>
      </fieldset>
    </>
  )
}
