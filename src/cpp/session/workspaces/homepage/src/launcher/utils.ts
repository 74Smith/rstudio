import type { Cluster, InfoResult, ResourceLimit, ResourceProfile } from "@/lib/api/launcher_types"
import { prettifyName } from "@/lib/formatter"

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

export function unFormatNumber(num: string, units: string) {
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
    return "Enter a number."
  }

  // negatives don't make any sense for any resource limit
  // zero doesn't make sense for most
  let allowZero = false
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

  if (num < 0) {
    return "Enter a positive number."
  }

  if (!allowZero && num == 0) {
    return "Enter a number greater than 0."
  }

  // Validate the maximum value (but only if we have one)
  if (typeof maxValue === "string" && typeof units === "string") {
    const max = Number(maxValue)
    if (!Number.isNaN(max) && num > max) {
      return `Enter a maximum of ${maxValue} ${units}.`
    }
  }

  return
}

function validateProfile(cluster: Cluster, profile: ResourceProfile): string[] {
  const errors: string[] = []
  for (const baseLimit of cluster.resourceLimits ?? []) {
    if (typeof baseLimit.maxValue !== "string") {
      continue
    }

    const profileLimit = profile.limits?.find((limit) => limit.type === baseLimit.type)
    if (!profileLimit) {
      continue
    }

    if (
      typeof profileLimit.defaultValue === "string" &&
      Number(profileLimit.defaultValue) > Number(baseLimit.maxValue)
    ) {
      errors.push(
        `"Profile default value "${profileLimit.defaultValue}" exceeds the maximum configured value of "${baseLimit.maxValue}"`
      )
      break
    }

    if (typeof profileLimit.value === "string" && Number(profileLimit.value) > Number(baseLimit.maxValue)) {
      errors.push(
        `"${fieldName(profileLimit.type)}" value "${profileLimit.value}" exceeds the maximum configured value of "${baseLimit.maxValue}"`
      )
      break
    }
  }

  if (profile.queue && !cluster.queues?.find((queue) => queue === profile.queue)) {
    errors.push(`Profile specifies invalid queue "${profile.queue}"`)
  }

  return errors
}

export function postProcessInfo(info: InfoResult) {
  const adjustLimit = (resourceLimit: ResourceLimit) => {
    const units = resourceUnits(resourceLimit.type)
    if (!units) {
      return
    }
    if (typeof resourceLimit.maxValue === "string" && resourceLimit.maxValue) {
      resourceLimit.maxValue = formatNumber(resourceLimit.maxValue, units)
    }
    if (typeof resourceLimit.value === "string" && resourceLimit.value) {
      resourceLimit.value = formatNumber(resourceLimit.value, units)
    }
    if (typeof resourceLimit.defaultValue === "string" && resourceLimit.defaultValue) {
      resourceLimit.defaultValue = formatNumber(resourceLimit.defaultValue, units)
    }
  }

  for (const cluster of info.clusters) {
    for (const resourceLimit of cluster.resourceLimits ?? []) {
      adjustLimit(resourceLimit)
    }
    for (const placementConstraint of cluster.placementConstraints ?? []) {
      // highly cursed name trimming
      placementConstraint.name = placementConstraint.name.trim()
    }
    for (const resourceProfile of cluster.resourceProfiles ?? []) {
      if (resourceProfile.displayName === resourceProfile.name) {
        resourceProfile.displayName = prettifyName(resourceProfile.name)
      }
      if (resourceProfile.limits?.length) {
        for (const resourceLimit of resourceProfile.limits) {
          adjustLimit(resourceLimit)
        }
      }

      resourceProfile.validationErrors = validateProfile(cluster, resourceProfile)
    }
  }

  return info
}
