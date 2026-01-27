import type {
  ZodCluster,
  ZodGetInfoResult,
  ZodImage,
  ZodPlacementConstraint,
  ZodResourceLimit,
  ZodResourceProfile
} from "@/lib/api/launcher_schemas"
import { ShowClusterTypes, type ShowClusterType } from "@/lib/api/launcher_types"
import type { Workbench } from "@/lib/workbenches"

export function fieldName(type: string) {
  let name = ""
  switch (type) {
    case "cpuCount":
      name = "CPUs"
      break
    case "cpuTime":
      name = "CPU Time"
      break
    case "memory":
      name = "Memory"
      break
    case "memorySwap":
      name = "Swap"
      break
    default:
      // unknown type - must be plugin specific
      name = type
      break
  }
  return name
}

export function idName(type: string) {
  const formatted = fieldName(type)
  return formatted.replaceAll(" ", "_").toLowerCase()
}

export function resourceUnits(limitType: string) {
  let units = ""
  switch (limitType) {
    case "cpuCount":
      units = "CPUs"
      break
    case "memory":
    case "memorySwap":
      units = "GB"
      break
  }
  return units
}

// there will be an asymmetry here due to (fixed 2) rounding
// but that's fine for our purposes
// e.g. 2000 mb (1.953125 gb) -> 1.95 gb -> 1996.8 mb
export function formatNumber(num?: string, units?: string) {
  if (!num) return num

  let parsed = Number(num)
  if (Number.isNaN(parsed)) {
    return num
  }
  // Launcher gives us limits in MB, so we need to convert them when
  // using GB for the UI.
  if (units === "GB") {
    parsed = parsed / 1024.0
  }
  // Format with *up to* -- but hopefully fewer than -- two decimal places.
  return Number(parsed.toFixed(2)).toString()
}

export function unFormatNumber(num?: string, units?: string) {
  if (!num) return num

  const parsed = Number(num)
  if (Number.isNaN(parsed)) {
    return num
  }
  if (units === "GB") {
    return String(parsed * 1024.0)
  }
  return String(parsed)
}

export function validateInput(type: string, value?: string, maxValue?: string, units?: string): string | undefined {
  // It's okay to enter nothing as that'll just result in default behavior
  if (typeof value === "undefined" || value === "") {
    return
  }

  // First, make sure it's a number
  const num = Number(value)
  if (Number.isNaN(num)) {
    return "Enter a number"
  }

  // negatives don't make any sense for any resource limit
  // zero doesn't make sense for most
  let allowZero = false
  let allowNegative = false
  switch (type) {
    case "cpuCount":
    case "cpuTime":
    case "memory":
    case "memorySwap":
      allowZero = false
      break
    default:
      // unknown type - must be plugin specific
      allowZero = true
      break
  }

  // max value less than 0 means "the limit is disabled / not applicable"
  // the value itself should be preconfigured to not exceed the max in that case
  // and the users cannot change them via the UI
  const max = Number(maxValue)
  if (!Number.isNaN(max) && max < 0) {
    allowNegative = true
  }

  if (!allowNegative && num < 0) {
    return "Enter a positive number"
  }

  if (!allowZero && num == 0) {
    return "Enter a number greater than 0"
  }

  // Validate the maximum value
  if (typeof maxValue === "string" && typeof units === "string") {
    const max = Number(maxValue)
    if (!Number.isNaN(max)) {
      if (max === 0) {
        // special case: max of 0 means "no limit"
        return
      }
      if (num > max) {
        return `Enter a maximum of ${formatNumber(maxValue, units) ?? maxValue} ${units}`
      }
    }
  }

  return
}

export function getAvailableClusters(
  info: Pick<ZodGetInfoResult, "clusters">,
  workbench?: Workbench,
  showType: ShowClusterType = ShowClusterTypes.Interactive
) {
  if (!workbench) {
    return []
  }
  const result = new Set<ZodCluster>()

  for (const cluster of info.clusters) {
    const workbenchInfo = cluster.workbenches[workbench]
    if (!workbenchInfo) {
      continue
    }
    switch (showType) {
      case ShowClusterTypes.Interactive:
        if (workbenchInfo.supports_interactive_sessions) {
          result.add(cluster)
        }
        break
      case ShowClusterTypes.NonInteractive:
        if (workbenchInfo.supports_adhoc_jobs) {
          result.add(cluster)
        }
        break
      default:
        result.add(cluster)
        break
    }
  }

  // Sort the clusters so they're always displayed in the same order
  return Array.from(result.values()).sort((a: ZodCluster, b: ZodCluster) => a.name.localeCompare(b.name))
}

export function getAvailableImages(
  workbench?: Workbench,
  cluster?: Pick<ZodCluster, "images" | "workbenches">,
  showType: ShowClusterType = ShowClusterTypes.Interactive
) {
  if (!workbench || !cluster) {
    return []
  }

  const result = new Set<ZodImage>()
  for (const image of cluster.images) {
    const workbenchInfo = image.workbenches[workbench]
    if (!workbenchInfo) {
      continue
    }
    switch (showType) {
      case ShowClusterTypes.Interactive:
        if (workbenchInfo.supports_interactive_sessions) {
          result.add(image)
        }
        break
      case ShowClusterTypes.NonInteractive:
        if (workbenchInfo.supports_adhoc_jobs) {
          result.add(image)
        }
        break
      case ShowClusterTypes.All:
      default:
        result.add(image)
        break
    }
  }

  return Array.from(result.values()).sort((a, b) => a.image.localeCompare(b.image))
}

export function isResourceLimitDisabled(limit?: Pick<ZodResourceLimit, "maxValue">): boolean {
  const max = Number(limit?.maxValue)
  return !Number.isNaN(max) && max < 0
}

export function getResourceLimits(
  cluster?: Pick<ZodCluster, "resourceLimits">,
  profile?: Pick<ZodResourceProfile, "limits">
): ZodResourceLimit[] {
  const combinedLimits = new Map<string, ZodResourceLimit>(
    (cluster?.resourceLimits ?? []).map((lim) => [lim.type, lim])
  )
  for (const profileLimit of profile?.limits ?? []) {
    const existingLimit = combinedLimits.get(profileLimit.type)

    const existingMax = existingLimit?.maxValue ? Number(existingLimit.maxValue) : Infinity
    const profileMax = profileLimit.maxValue ? Number(profileLimit.maxValue) : Infinity
    const maxValue = Number(profileMax < existingMax ? profileLimit.maxValue : existingLimit?.maxValue)

    const defaultValue = Number(
      profileLimit.value ?? profileLimit.defaultValue ?? existingLimit?.value ?? existingLimit?.defaultValue ?? maxValue
    )

    combinedLimits.set(profileLimit.type, {
      type: profileLimit.type,
      value: profileLimit.value ?? existingLimit?.value,

      // pick the profile-level default value
      // condense the "value" key into "defaultValue"
      // this function only ever returns resource limits before any user modifications (to value),
      // so the `value` and `defaultValue` are the same thing

      // the ultimate fallback is the maxValue if it's there
      defaultValue: !Number.isNaN(defaultValue) ? String(defaultValue) : undefined,

      // pick the lower of the max values
      // prefer the existingLimit value
      maxValue: Number.isFinite(maxValue) ? String(maxValue) : undefined
    })
  }

  // jam the default value into the value - they are the same here, but both should be populated
  return Array.from(combinedLimits.values()).map((limit) => {
    const value = Number(limit.value ?? limit.defaultValue ?? limit.maxValue)
    return {
      ...limit,
      value: !Number.isNaN(value) ? String(value) : (limit.value ?? limit.defaultValue ?? limit.maxValue),
      defaultValue: limit.value ?? limit.defaultValue ?? limit.maxValue
    }
  })
}

export function getPlacementConstraints(
  cluster?: Pick<ZodCluster, "placementConstraints">,
  profile?: ZodResourceProfile
): ZodPlacementConstraint[] {
  const result = new Map<string, { options: Set<string>; defaultValue?: string }>()

  for (const placementConstraint of profile?.placementConstraints ?? []) {
    const existingConstr = result.get(placementConstraint.name)
    const options = existingConstr?.options ?? new Set<string>()

    if (typeof placementConstraint.value === "string") {
      options.add(placementConstraint.value)
    }

    result.set(placementConstraint.name, {
      options,
      // prefer profile values over existing constraint default values
      defaultValue: placementConstraint.value ?? existingConstr?.defaultValue
    })
  }

  // add any placement constraints from the cluster that aren't in the profile
  for (const placementConstraint of cluster?.placementConstraints ?? []) {
    const existingConstr = result.get(placementConstraint.name)
    const options = existingConstr?.options ?? new Set<string>()

    if (typeof placementConstraint.value === "string") {
      options.add(placementConstraint.value)
    }

    result.set(placementConstraint.name, {
      options,
      // try to use existing profile value, otherwise fall back to cluster value
      defaultValue: existingConstr?.defaultValue ?? placementConstraint.value
    })
  }

  return Array.from(result.entries()).map(([name, { options, defaultValue }]) => ({
    name,
    options: Array.from(options.values()),
    value: defaultValue
  }))
}

export function getDefaultImage(
  info: Pick<ZodGetInfoResult, "workbenches">,
  workbench?: Workbench,
  cluster?: Pick<ZodCluster, "supportsContainers" | "defaultImage" | "images" | "workbenches">
): string | undefined {
  if (!workbench) {
    return
  }

  // precedence for defaults: workbench default image > cluster default image > first available image in cluster images
  if (!cluster?.supportsContainers) {
    return
  }

  const workbenchDefaultImage = info.workbenches[workbench]?.default_image
  if (workbenchDefaultImage) {
    return workbenchDefaultImage
  }

  const availableImages = getAvailableImages(workbench, cluster)

  if (cluster.defaultImage) {
    return cluster.defaultImage
  }

  const firstAvailableImage = availableImages.at(0)
  if (firstAvailableImage) {
    return firstAvailableImage.image
  }
}

export function getDefaultQueue(cluster?: Pick<ZodCluster, "defaultQueue" | "queues">): string | undefined {
  // there must be at least one queue to have a default
  // queues list is selected from slurm's queues,
  // so any default value must be within that list to be valid
  //
  // this behavior is different than images, which can specify a default that
  // isn't explicitly set in the list of images
  // launcher's plugins do not query for image lists as a source of truth
  if (!cluster || cluster.queues.length === 0) {
    return
  }
  if (cluster.defaultQueue && cluster.queues.includes(cluster.defaultQueue)) {
    return cluster.defaultQueue
  }
  return cluster.queues.at(0)
}

export function getDefaultProfile(cluster?: Pick<ZodCluster, "resourceProfiles">): ZodResourceProfile | undefined {
  if (!cluster) {
    return
  }
  return cluster.resourceProfiles.find((profile) => profile.validationErrors.length === 0)
}

export function validateResourceProfile(
  cluster?: Pick<ZodCluster, "queues" | "resourceLimits">,
  profile?: Pick<ZodResourceProfile, "limits" | "queue">
): string[] {
  const errors: string[] = []
  if (!cluster || !profile) {
    return errors
  }

  const clusterLimits = getResourceLimits(cluster)
  const profileLimits = getResourceLimits(cluster, profile)

  for (const limit of profileLimits) {
    const clusterLimit = clusterLimits.find((cl) => cl.type === limit.type)

    const value = limit.value ?? limit.defaultValue
    if (typeof value === "undefined") {
      continue
    }

    // getResourceLimits clamps the maxValue to the minimum of cluster/profile maxValues when
    // merging profile and cluster limits
    // so we only need to check against limit.maxValue here
    const maxValue = limit.maxValue ?? clusterLimit?.maxValue
    const max = Number(maxValue)

    // this disables the limit
    if (isResourceLimitDisabled({ maxValue })) {
      const num = Number(value)
      if (!Number.isNaN(num) && num > max) {
        const actualValue = `${formatNumber(value, resourceUnits(limit.type)) ?? value} ${resourceUnits(limit.type)}`
        errors.push(
          `${fieldName(limit.type)} has a profile value (${actualValue}) but the limit is disabled (negative maximum)`
        )
      }
    } else {
      const error = validateInput(
        limit.type,
        value,
        !Number.isNaN(max) ? String(max) : maxValue,
        resourceUnits(limit.type)
      )
      if (error) {
        const actualValue = `${formatNumber(value, resourceUnits(limit.type)) ?? value} ${resourceUnits(limit.type)}`
        errors.push(`${fieldName(limit.type)} is ${actualValue} - ${error}`)
      }
    }
  }

  // force the queue in the profile to be in the list of available queues for the cluster
  if (profile.queue && !cluster.queues.includes(profile.queue)) {
    errors.push(`Queue "${profile.queue}" is not available on this cluster`)
  }

  return errors
}
