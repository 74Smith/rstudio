import type { StoreApi } from "zustand"
import type { LauncherStore } from "./launcher_store"
import { AWS } from "@/credentials/aws"
import { Databricks } from "@/credentials/databricks"
import { Snowflake } from "@/credentials/snowflake"
import { ApiClient } from "@/lib/api/api_client"
import type {
  Cluster,
  Image,
  InfoResult,
  LaunchSpec,
  ResourceLimit,
  ResourceProfile,
  ShowClusterType,
  WorkbenchInfo
} from "@/lib/api/launcher_types"
import { ShowClusterTypes } from "@/lib/api/launcher_types"
import type { ZodRecentProject, ZodRecentProjectMultiId, ZodSession } from "@/lib/api/schemas"
import { Evt } from "@/lib/evt"
import { prettifyName } from "@/lib/formatter"
import { JupyterLab, JupyterNotebook, Positron, RStudio, workbenchName, type Workbench } from "@/lib/workbenches"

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

interface LauncherClientEvents {
  "get-info": (info: InfoResult) => void
  "spec-updated": (spec: LaunchSpec) => void
  "info-updated": (info: InfoResult) => void
  "can-start": (start: boolean) => void
  "set-workbench": (workbench: Workbench) => void
  "set-project": (project?: ZodRecentProject) => void
  error: (err: Error) => void
  fatal: (err: string) => void
}

interface LauncherClientInitProps {
  store?: StoreApi<LauncherStore>
  project?: Pick<ZodRecentProjectMultiId, "id" | "ids" | "name" | "path" | "workbenches">
  workbenches?: Workbench[]
  workbench?: Workbench
  session?: Pick<ZodSession, "id" | "launch_parameters" | "url">
  info?: InfoResult
  defaultNames?: Map<Workbench, string>
}

export default class LauncherClient extends Evt<LauncherClientEvents> {
  apiClient: ApiClient
  emptyProjectId?: string
  username?: string
  rpcUrlPrefix = "../../../"

  info?: InfoResult
  spec: LaunchSpec = {
    cluster: "",
    container_image: "",
    default_image: "",
    container_images: [],
    placement_constraints: [],
    queues: [],
    name: "New Session",
    resource_limits: []
  }
  session?: Pick<ZodSession, "id" | "launch_parameters" | "url">
  customName = false

  sessionPrereqs: Record<string, boolean> = {
    lang: true,
    allowInsecure: true
  }

  workbench?: Workbench

  project?: Pick<ZodRecentProjectMultiId, "id" | "ids" | "name" | "path">
  workbenches?: Workbench[] = []
  defaultNames?: Map<Workbench, string>

  aws?: AWS
  databricks?: Databricks
  snowflake?: Snowflake

  // Store the last container image selected per cluster.
  store?: StoreApi<LauncherStore>

  constructor(apiClient: ApiClient, providers?: { aws?: AWS; databricks?: Databricks; snowflake?: Snowflake }) {
    super()

    this.apiClient = apiClient

    if (providers) {
      this.aws = providers.aws
      this.databricks = providers.databricks
      this.snowflake = providers.snowflake

      this.aws?.on("set-active-credential", (role) => {
        if (!this.aws?.use) {
          this.updateLaunchSpec({ aws_role: undefined })
          return
        }
        this.updateLaunchSpec({ aws_role: role })
      })
      this.aws?.on("set-use-credential", (use) => {
        if (use && !this.aws?.canUse()) {
          this.updateLaunchSpec({ aws_role: undefined })
        }
      })
      this.databricks?.on("set-active-credential", (instance) => {
        if (!this.databricks?.use) {
          this.updateLaunchSpec({ databricks_instance: undefined })
          return
        }
        this.updateLaunchSpec({ databricks_instance: instance })
      })
      this.databricks?.on("set-use-credential", (use) => {
        if (use && !this.databricks?.canUse()) {
          this.updateLaunchSpec({ databricks_instance: undefined })
        }
      })
      this.snowflake?.on("set-active-credential", (uid) => {
        if (!this.snowflake?.use) {
          this.updateLaunchSpec({ snowflake_account: undefined, snowflake_role: undefined })
          return
        }
        const [, role] = this.snowflake.getCredential(uid)
        if (!role) {
          this.updateLaunchSpec({ snowflake_account: undefined, snowflake_role: undefined })
          return
        }
        this.updateLaunchSpec({ snowflake_account: role.account_id, snowflake_role: role.name })
      })
      this.snowflake?.on("set-use-credential", (use) => {
        if (use && !this.snowflake?.canUse()) {
          this.updateLaunchSpec({ snowflake_account: undefined, snowflake_role: undefined })
        }
      })
    }
  }

  async init({ store, project, workbenches, workbench, session, info, defaultNames }: LauncherClientInitProps) {
    console.log("initializing launcher client with session: ", session)

    if (store) {
      this.store = store
    }

    if (defaultNames) {
      this.defaultNames = defaultNames
    }

    // We can only initialize for a session or a project, not both.
    if (session) {
      this.session = session
      this.project = undefined
    } else if (project) {
      this.project = project
      this.session = undefined
    } else {
      this.session = undefined
      this.project = undefined
    }

    this.spec = { ...this.spec }
    this.customName = false

    if (project) {
      this.spec.name = `${project.name} Session`
    }

    /*
    await this.aws.init()
    await this.databricks.init()
    await this.snowflake.init()
    */

    if (![JupyterLab, JupyterNotebook].includes(workbench ?? "")) {
      if (this.spec.aws_role) {
        this.aws?.setActiveCredential(this.spec.aws_role)
      }

      if (this.spec.databricks_instance) {
        this.databricks?.setActiveCredential(this.spec.databricks_instance)
      }

      const snowflakeRoleUid = this.snowflake?.getSnowflakeCredUid(
        this.spec.snowflake_account,
        this.spec.snowflake_role
      )
      if (snowflakeRoleUid) {
        this.snowflake?.setActiveCredential(snowflakeRoleUid)
      }
    }

    if (info) {
      this.info = this.postProcessInfo(info)
    }

    if (!this.info) {
      const info = await this.getInfo()
      if (!info) {
        return
      }

      this.info = this.postProcessInfo(info)

      this.aws?.setUseCredential(true)
      this.databricks?.setUseCredential(true)
      this.snowflake?.setUseCredential(true)
    }

    // Set the supported workbenches
    if (workbenches?.length) {
      // Allow `init()` overrides
      this.workbenches = workbenches
    } else if (project) {
      // Use project workbenches
      this.workbenches = project.workbenches
    } else {
      // Fallback
      this.workbenches = Object.keys(this.info.workbenches) as Workbench[] // TODO: get a ZOD validation on this
    }

    // Set the default workbench
    if (workbench) {
      // Allow `init()` overrides
      this.spec.name = this.getDefaultName(workbench)
      this.setWorkbench(workbench)
    } else if (workbenches?.length === 1) {
      // Pick first workbench from supported workbenches
      const workbench = workbenches.at(0)
      if (workbench) {
        this.spec.name = this.getDefaultName(workbench)
        this.setWorkbench(workbench)
      }
    } else {
      const favoriteWorkbench = this.getFavoriteWorkbench(workbenches)
      if (favoriteWorkbench) {
        // Favorite
        this.spec.name = this.getDefaultName(favoriteWorkbench)
        this.setWorkbench(favoriteWorkbench)
      } else if (this.workbenches.length >= 1) {
        // Fallback, with preference for Positron
        const workbench = this.workbenches.find((wb) => wb === Positron) ?? this.workbenches.at(0)
        if (workbench !== undefined) {
          this.spec.name = this.getDefaultName(workbench)
          this.setWorkbench(workbench)
        }
      }
    }

    if (!this.spec.cluster && this.info.clusters.at(0)) {
      this.setCluster(this.info.clusters[0].name)
    } else if (this.session?.launch_parameters?.cluster || this.spec.cluster) {
      // force an update by clearing the cluster and setting it again
      const clusterName = this.session?.launch_parameters?.cluster ?? this.spec.cluster
      this.spec.cluster = ""
      this.setCluster(clusterName)
    }

    if (this.session?.launch_parameters) {
      this.setCluster(this.session.launch_parameters.cluster)
      this.spec = { ...this.spec, ...this.session.launch_parameters }
      this.spec.resource_limits = this.session.launch_parameters.resource_limits.map((limit) => ({
        ...limit,
        value: formatNumber(limit.value, resourceUnits(limit.type)) ?? limit.value
      }))
      if (this.session.launch_parameters.container_image) {
        this.setImage(this.session.launch_parameters.container_image)
      }
      if (this.session.launch_parameters.resource_profile) {
        this.setProfile(this.session.launch_parameters.resource_profile)
      }
    } else {
      this.fire("spec-updated", this.spec)
    }
    this.fire("info-updated", this.info)
  }

  setCluster(clusterName: string) {
    if (this.spec.cluster === clusterName) {
      return
    }

    const cluster = this.getCluster(clusterName)
    if (!cluster) {
      return
    }

    this.spec = {
      ...this.spec,
      cluster: clusterName,
      placement_constraints: [],
      resource_limits: [],
      resource_profile: "",
      container_image: ""
    }

    if (cluster.resourceProfiles) {
      const firstValidProfile = cluster.resourceProfiles.find((profile) => !profile.validationErrors?.length)
      if (firstValidProfile) {
        this.spec.resource_profile = firstValidProfile.name
      }
    }

    // if unknown images are allowed, then use the image directly from the session if it's there
    if (cluster.supportsContainers) {
      if (cluster.allowUnknownImages && this.session?.launch_parameters?.container_image) {
        this.spec.container_image = this.session.launch_parameters.container_image
      } else {
        const defaultImage = this.getDefaultImage()
        if (defaultImage) {
          this.spec.container_image = defaultImage
        }
      }
    }

    const profile = this.getProfile()
    if (profile?.name) {
      this.spec.resource_profile = profile.name
    }
    if (profile?.limits?.length) {
      this.spec.resource_limits.push(...profile.limits.map((limit) => ({ ...limit })))
    }

    let queue = ""
    if (profile?.queue) {
      // this ignores empty queues
      queue = profile.queue
    } else if (cluster.defaultQueue) {
      queue = cluster.defaultQueue
    }
    if (queue && cluster.queues?.find((q) => q === queue)) {
      this.spec.queues = [queue]
    } else {
      // use first available if none is found in existing queues
      const firstAvailableQueue = cluster.queues?.at(0)
      this.spec.queues = firstAvailableQueue ? [firstAvailableQueue] : []
    }

    this.fire("can-start", this.canStartSession())
    this.fire("spec-updated", this.spec)
  }

  getCluster(clusterName = this.spec.cluster) {
    return this.getAvailableClusters().find((cluster) => cluster.name === clusterName)
  }

  setProject(project?: ZodRecentProjectMultiId) {
    this.project = project
    this.fire("set-project", project)
  }

  setWorkbench(workbench: Workbench) {
    if (this.workbench === workbench) {
      return
    }

    this.workbench = workbench

    const updates: Partial<LaunchSpec> = {}

    if ([JupyterLab, JupyterNotebook].includes(workbench)) {
      // clear the spec of any credential
      updates.aws_role = undefined
      updates.databricks_instance = undefined
      updates.snowflake_role = undefined
      updates.snowflake_account = undefined
    }

    if (!this.customName) {
      updates.name = this.getDefaultName(workbench)
    }

    const workbenchInfo = this.info?.workbenches[workbench]
    if (workbenchInfo) {
      const workbenchAvailable = workbenchInfo.lang?.available ?? true
      const allowInsecure = (workbenchInfo.allow_insecure_context ?? true) ? true : window.isSecureContext
      this.updateSessionPrereqs({
        lang: workbenchAvailable,
        allowInsecure
      })

      if (workbenchInfo.default_cluster) {
        this.setCluster(workbenchInfo.default_cluster)
      } else {
        const availableClusters = this.getAvailableClusters(workbench)
        this.setCluster(availableClusters[0].name)
      }

      const cluster = this.getCluster()
      if (cluster?.supportsContainers) {
        const workbenchDefaultImage = workbenchInfo.default_image
        if (workbenchDefaultImage) {
          updates.container_image = workbenchDefaultImage
        }
      }
    }

    if (!this.spec.cluster) {
      const availableClusters = this.getAvailableClusters(workbench)
      this.setCluster(availableClusters[0].name)
    }

    if (Object.keys(updates).length) {
      this.updateLaunchSpec(updates)
    }

    this.fire("set-workbench", workbench)
  }

  getImage() {
    // precedence: spec image > current session image > last used image > default image on workbench > default image on cluster > first available image in cluster images
    const cluster = this.getCluster()

    // no cluster or no container support means no image is possible
    if (!cluster?.supportsContainers) {
      return
    }

    const availableImages = this.getAvailableImages(cluster)
    const isAvailable = (image: string): boolean => {
      // allowUnknownImages means any image is always allowed, so skip the availability check
      return cluster.allowUnknownImages ?? !!availableImages.find((img) => img.image === image)
    }

    // attempt to get the spec image
    let result: string | undefined = this.spec.container_image
    if (result && isAvailable(result)) {
      return result
    }

    // attempt to get the session image
    result = this.session?.launch_parameters?.container_image
    if (result && isAvailable(result)) {
      return result
    }

    // attempt to get the last used image
    result = this.store?.getState().lastUsedImages[cluster.name]
    if (result && isAvailable(result)) {
      return result
    }

    // attempt to get the default image for the workbench
    return this.getDefaultImage()
  }

  setImage(image?: string) {
    const cluster = this.getCluster()
    if (!cluster?.supportsContainers) {
      return
    }

    const updates: { container_image?: string } = {}

    if (cluster.allowUnknownImages) {
      updates.container_image = image
    } else {
      const availableImages = this.getAvailableImages(cluster)
      if (!availableImages.find((img) => img.image === image)) {
        return
      }
      updates.container_image = image
    }

    this.updateLaunchSpec(updates)
  }

  getDefaultImage() {
    // precedence for defaults: workbench default image > cluster default image > first available image in cluster images
    const cluster = this.getCluster()
    if (!cluster?.supportsContainers) {
      return
    }

    if (this.workbench) {
      const workbenchDefaultImage = this.info?.workbenches[this.workbench]?.default_image
      if (workbenchDefaultImage) {
        return workbenchDefaultImage
      }
    }

    const availableImages = this.getAvailableImages(cluster)

    if (cluster.defaultImage) {
      return cluster.defaultImage
    }

    const firstAvailableImage = availableImages.at(0)
    if (firstAvailableImage) {
      return firstAvailableImage.image
    }
  }

  setProfile(profile: string) {
    const resourceProfile = this.getProfile(profile)
    const updates: Partial<LaunchSpec> = {
      resource_profile: profile
    }
    if (resourceProfile) {
      if (resourceProfile.limits?.length) {
        updates.resource_limits = resourceProfile.limits.map((limit) => ({ ...limit }))
      }

      if (resourceProfile.placementConstraints?.length) {
        updates.placement_constraints = resourceProfile.placementConstraints.map((con) => ({ ...con }))
      }

      if (resourceProfile.queue) {
        // this ignores empty queues
        const cluster = this.getCluster()
        if (cluster?.queues?.find((queue) => queue === resourceProfile.queue)) {
          updates.queues = [resourceProfile.queue]
        }
      }
    }

    this.updateLaunchSpec(updates)
  }

  setName(name: string) {
    this.customName = true
    this.updateLaunchSpec({ name })
  }

  updateDefaultNames(defaultNames: Map<Workbench, string>) {
    this.defaultNames = defaultNames
    if (!this.customName && this.workbench) {
      this.updateLaunchSpec({ name: this.getDefaultName(this.workbench) })
    }
  }

  getProfile(profile = this.spec.resource_profile) {
    if (!this.spec.cluster || !this.info) {
      return
    }

    const cluster = this.info.clusters.find((cluster) => cluster.name === this.spec.cluster)
    if (!cluster) {
      return
    }

    if (!cluster.resourceProfiles?.length || !profile) {
      const defaultProfile = cluster.resourceProfiles?.find(
        (resourceProfile) => resourceProfile.name.toLowerCase() === "default"
      )
      return {
        name: "",
        ...defaultProfile,
        limits: (defaultProfile?.limits ?? cluster.resourceLimits ?? []).map((limit) => ({ ...limit })),
        placementConstraints: (defaultProfile?.placementConstraints ?? cluster.placementConstraints ?? []).map(
          (con) => ({ ...con })
        )
      }
    }

    const resourceProfile = cluster.resourceProfiles.find((resourceProfile) => resourceProfile.name === profile)
    if (!resourceProfile) {
      return
    }

    return resourceProfile
  }

  validateProfile(cluster: Cluster, profile: ResourceProfile): string[] {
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

  canStartSession() {
    if (this.validateLaunchSpec().length) {
      return false
    }

    for (const key in this.sessionPrereqs) {
      if (!this.sessionPrereqs[key]) {
        return false
      }
    }

    const credentials = [
      this.spec.aws_role,
      this.spec.databricks_instance,
      this.snowflake?.getSnowflakeCredUid(this.spec.snowflake_account, this.spec.snowflake_role)
    ]

    for (const [index, provider] of [this.aws, this.databricks, this.snowflake].entries()) {
      if (!credentials[index]) {
        continue
      }
      if (!provider?.use) {
        continue
      }
      if (!provider.canUse(credentials[index])) {
        return false
      }
    }

    return true
  }

  getDefaultName(workbench: Workbench) {
    if (this.session?.launch_parameters?.name) {
      return this.session.launch_parameters.name
    }

    if (this.workbenches?.length && this.defaultNames?.size) {
      const defaultName = this.defaultNames.get(workbench)
      if (defaultName) {
        return defaultName
      }
    }
    return `${workbenchName(workbench)} Session`
  }

  getAvailableClusters(workbench = this.workbench, showType: ShowClusterType = ShowClusterTypes.Interactive) {
    if (!workbench) {
      return []
    }

    // Filter out the clusters to only show the available clusters for this selected workbench
    const filter = (cluster: Cluster, property: keyof WorkbenchInfo) => {
      const workbenchInfo = cluster.workbenches[workbench]
      return !!workbenchInfo[property]
    }

    let result: Cluster[] = []
    if (!this.info) {
      return result
    }

    switch (showType) {
      case ShowClusterTypes.Interactive:
        result = this.info.clusters.filter((cluster) => filter(cluster, "supports_interactive_sessions"))
        break
      case ShowClusterTypes.NonInteractive:
        result = this.info.clusters.filter((cluster) => filter(cluster, "supports_adhoc_jobs"))
        break
      default:
        result = [
          ...this.info.clusters.filter((cluster) => filter(cluster, "supports_interactive_sessions")),
          ...this.info.clusters.filter((cluster) => filter(cluster, "supports_adhoc_jobs"))
        ]
        break
    }

    // this is a fatal configuration, and would prevent users from launching any sessions
    if (!result.length) {
      this.fire(
        "fatal",
        `There are no available clusters for workbench ${workbench}. Please contact your administrator to resolve this issue.`
      )
    }

    // Sort the clusters so they're always displayed in the same order
    result.sort((a: Cluster, b: Cluster) => a.name.localeCompare(b.name))
    return result
  }

  getAvailableImages(
    cluster: Cluster,
    workbench = this.workbench,
    showType: ShowClusterType = ShowClusterTypes.Interactive
  ) {
    if (!workbench) {
      return []
    }

    const filter = (image: Image, property: keyof WorkbenchInfo) => {
      const workbenchInfo = image.workbenches[workbench]
      return !!workbenchInfo[property]
    }
    let result: Image[] = []
    switch (showType) {
      case ShowClusterTypes.Interactive:
        result = cluster.images.filter((cluster) => filter(cluster, "supports_interactive_sessions"))
        break
      case ShowClusterTypes.NonInteractive:
        result = cluster.images.filter((cluster) => filter(cluster, "supports_adhoc_jobs"))
        break
      case ShowClusterTypes.All:
      default:
        result = [
          ...cluster.images.filter((cluster) => filter(cluster, "supports_interactive_sessions")),
          ...cluster.images.filter((cluster) => filter(cluster, "supports_adhoc_jobs"))
        ]
        break
    }

    result.sort((a: Image, b: Image) => a.image.localeCompare(b.image))

    return result
  }

  updateLaunchSpec(updates: Partial<LaunchSpec>) {
    this.spec = { ...this.spec, ...updates }
    this.fire("can-start", this.canStartSession())
    this.fire("spec-updated", this.spec)
  }

  setResourceLimit(type: string, value?: string) {
    if (typeof value === "undefined") {
      return
    }

    const updates = {
      type,
      value
    }

    const cluster = this.getCluster()
    const profile = this.getProfile()
    const allLimits = [...(cluster?.resourceLimits ?? []), ...(profile?.limits ?? [])]
    if (!allLimits.find((limit) => limit.type === type)) {
      return
    }

    let error: string | undefined
    const existingLimitIndex = this.spec.resource_limits.findIndex((limit) => limit.type === type)
    if (existingLimitIndex === -1) {
      this.spec.resource_limits.push(updates)
      const clusterLimit = { ...this.getResourceLimit(type), ...updates }
      const units = resourceUnits(clusterLimit.type)
      error = validateInput(clusterLimit.type, clusterLimit.value, clusterLimit.maxValue, units)
    } else {
      const updatedLimit = { ...this.spec.resource_limits[existingLimitIndex], ...updates }
      const clusterLimit = { ...this.getResourceLimit(type), ...updatedLimit }
      this.spec.resource_limits[existingLimitIndex] = updatedLimit
      this.spec.resource_limits = [...this.spec.resource_limits]
      const units = resourceUnits(clusterLimit.type)
      error = validateInput(clusterLimit.type, clusterLimit.value, clusterLimit.maxValue, units)
    }

    // set the value anyway since the user is expecting to see an updated value in the input
    // the spec won't pass final validation before launching either way
    this.fire("can-start", this.canStartSession())
    this.fire("spec-updated", this.spec)

    return error
  }

  getResourceLimit(type: string) {
    const existingLimit = this.spec.resource_limits.find((limit) => limit.type === type)
    if (!existingLimit) {
      return
    }

    const cluster = this.getCluster()
    const profile = this.getProfile()
    const allLimits = [...(cluster?.resourceLimits ?? []), ...(profile?.limits ?? [])]
    const foundLimits = allLimits.filter((limit) => limit.type === type)

    const result = { ...existingLimit }
    for (const clusterLimit of foundLimits) {
      // profile limits always come after cluster limits
      // so they take precedence if they include max and default values
      if (typeof clusterLimit.maxValue === "string") {
        result.maxValue = clusterLimit.maxValue
      }
      if (typeof clusterLimit.defaultValue === "string") {
        result.defaultValue = clusterLimit.defaultValue
      }
    }
    return result
  }

  setPlacementConstraint(name: string, value?: string) {
    if (typeof value === "undefined") {
      return
    }

    const updates = {
      name,
      value
    }

    const cluster = this.getCluster()
    if (cluster) {
      if (cluster.placementConstraints && !cluster.placementConstraints.find((pc) => pc.name === name)) {
        return
      }
    }

    const existingConstraintIndex = this.spec.placement_constraints.findIndex((pc) => pc.name === name)
    if (existingConstraintIndex === -1) {
      this.spec.placement_constraints.push(updates)
      this.fire("can-start", this.canStartSession())
      this.fire("spec-updated", this.spec)
      return
    }

    const updatedConstraint = { ...this.spec.placement_constraints[existingConstraintIndex], ...updates }
    this.spec.placement_constraints[existingConstraintIndex] = updatedConstraint
    this.spec.placement_constraints = [...this.spec.placement_constraints]
    this.fire("can-start", this.canStartSession())
    this.fire("spec-updated", this.spec)
  }

  getPlacementConstraint(name: string) {
    let existingConstraint = this.spec.placement_constraints.find((constraint) => constraint.name === name)
    if (!existingConstraint) {
      // see if the resource profile has one
      const profile = this.getProfile()
      if (profile) {
        existingConstraint = profile.placementConstraints?.find((constraint) => constraint.name === name)
      }
    }
    if (!existingConstraint) {
      // see if the cluster has one
      const cluster = this.getCluster()
      if (cluster) {
        existingConstraint = cluster.placementConstraints?.find((constraint) => constraint.name === name)
      }
    }
    return existingConstraint
  }

  getPlacementConstraints(cluster: Cluster, profileName?: string) {
    const result = new Map<string, (string | undefined)[]>()

    const resourceProfile = cluster.resourceProfiles?.find((profile) => profile.name === profileName)
    if (resourceProfile?.placementConstraints?.length) {
      for (const placementConstraint of resourceProfile.placementConstraints) {
        let values = result.get(placementConstraint.name)
        if (!values) {
          values = []
          result.set(placementConstraint.name, values)
        }

        if (typeof placementConstraint.value === "string" && !values.includes(placementConstraint.value)) {
          values.push(placementConstraint.value)
        }
      }
    }

    // add any placement constraints from the cluster that aren't in the profile
    for (const placementConstraint of cluster.placementConstraints ?? []) {
      let values = result.get(placementConstraint.name)
      if (!values) {
        values = []
        result.set(placementConstraint.name, values)
      }

      if (typeof placementConstraint.value === "string" && !values.includes(placementConstraint.value)) {
        values.push(placementConstraint.value)
      }
    }

    return result
  }

  updateSessionPrereqs(updates: Record<string, boolean>) {
    this.sessionPrereqs = { ...this.sessionPrereqs, ...updates }
    this.fire("can-start", this.canStartSession())
  }

  async getInfo() {
    try {
      return await this.apiClient.getLauncherInfo()
    } catch (err) {
      console.error(err)
      this.fire("error", err as Error)
    }
  }

  postProcessInfo(info: InfoResult) {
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

        resourceProfile.validationErrors = this.validateProfile(cluster, resourceProfile)
      }
    }

    return info
  }

  prepareLaunchSpec(spec: LaunchSpec) {
    const result = structuredClone(spec)
    for (const [index, resourceLimit] of result.resource_limits.entries()) {
      if (!resourceLimit.value) {
        continue
      }
      const units = resourceUnits(resourceLimit.type)
      if (!units) {
        continue
      }
      result.resource_limits[index] = { ...resourceLimit, value: unFormatNumber(resourceLimit.value, units) }
    }

    result.placement_constraints = result.placement_constraints.filter((constraint) => constraint.value)

    // final cleanup in case something strange happened
    if (!this.aws?.canUse(result.aws_role) || !result.aws_role) {
      delete result.aws_role
    }
    if (!this.databricks?.canUse(result.databricks_instance) || !result.databricks_instance) {
      delete result.databricks_instance
    }
    if (
      !this.snowflake?.canUse(this.snowflake.getSnowflakeCredUid(result.snowflake_account, result.snowflake_role)) ||
      !result.snowflake_account ||
      !result.snowflake_role
    ) {
      delete result.snowflake_account
      delete result.snowflake_role
    }

    return result
  }

  async updateSessionLaunchParams(spec: LaunchSpec) {
    // it only makes sense to do this on resuming sessions
    if (!this.session?.id) {
      return
    }

    this.apiClient.updateSessionLaunchParams(spec, this.session.id)
  }

  async launchSession() {
    if (!this.canStartSession() || !this.workbench) {
      return
    }

    if (!this.emptyProjectId) {
      return
    }

    // Update session launch parameters, but don't wait for it to finish
    const spec = this.prepareLaunchSpec(this.spec)
    this.updateSessionLaunchParams(spec).then().catch()

    if (typeof this.spec.aws_role === "string") {
      this.aws?.setDefaultCredential(this.spec.aws_role)
    }
    if (typeof this.spec.databricks_instance === "string") {
      this.databricks?.setDefaultCredential(this.spec.databricks_instance)
    }
    if (typeof this.spec.snowflake_account === "string" && typeof this.spec.snowflake_role === "string") {
      this.snowflake?.setDefaultCredential(
        JSON.stringify({ defaultAccountId: this.spec.snowflake_account, defaultRole: this.spec.snowflake_role })
      )
    }

    if (spec.container_image) {
      this.setLastUsedImage(this.spec.cluster, this.spec.container_image)
    }

    // Capture API parameters in case the LaunchClient state is updated between API calls.
    const projectId =
      this.project?.ids.get(this.workbench === RStudio ? RStudio : "Extension") ??
      this.project?.id ??
      this.emptyProjectId
    const workingDir = this.project?.path ?? "~"
    const username = this.username ?? ""

    const session = this.session
      ? {
          project_id: projectId,
          name: this.spec.name,
          ...this.session,
          when: Date.now()
        }
      : await this.apiClient.newSessionUrl({
          launch_parameters: spec,
          workbench: this.workbench,
          project_id: projectId,
          working_directory: workingDir
        })

    this.customName = false

    if (!session.when) {
      session.when = Date.now()
    }

    // Launch the session
    await this.apiClient.launchSession(spec, session.url, username)

    // set the last-used workbench
    this.store?.getState().setLastUsedWorkbench(this.workbench, Date.now())

    // clear the custom name flag
    this.setName(this.getDefaultName(this.workbench))
    this.customName = false

    return session
  }

  validateLaunchSpec(spec = this.spec): [string, string][] {
    const cluster = this.getCluster()
    if (!cluster) {
      return [["cluster", "a cluster must be specified"]]
    }
    const profile = this.getProfile()

    const allLimits = [...(cluster.resourceLimits ?? []), ...(profile?.limits ?? [])]

    const errors: [string, string][] = []
    if (!this.spec.name.trim()) {
      errors.push(["Session name", "A session name is required"])
    }

    for (const limit of spec.resource_limits) {
      const clusterLimit = allLimits.find((lim) => lim.type === limit.type)
      if (profile?.name !== "custom") {
        if (!clusterLimit) {
          errors.push([limit.type, "additional limit has been added which is not in the cluster spec"])
        }
      }

      const units = resourceUnits(limit.type)
      const error = validateInput(limit.type, limit.value, limit.maxValue ?? clusterLimit?.maxValue, units)
      if (!error) {
        continue
      }
      errors.push([limit.type, error])
    }

    if (this.spec.placement_constraints.length) {
      const allPlacementConstraints = this.getPlacementConstraints(cluster, spec.resource_profile)
      for (const constraint of spec.placement_constraints) {
        if (!allPlacementConstraints.has(constraint.name)) {
          errors.push([
            constraint.name,
            "additional placement constraint has been added which is not in the cluster spec"
          ])
          continue
        }
      }
    }

    if (cluster.supportsContainers && !this.spec.container_image) {
      errors.push(["container image", `a container image must be specified for cluster "${cluster.name}"`])
    }

    return errors
  }

  public getLastUsedImage(cluster: string): string | undefined {
    return this.store?.getState().lastUsedImages[cluster]
  }

  public setLastUsedImage(cluster: string, image: string) {
    this.store?.getState().setLastUsedImage(cluster, image)
  }

  getFavoriteWorkbench(availableWorkbenches: Workbench[] = []): Workbench | undefined {
    if (!this.store) {
      return
    }

    const favoriteWorkbenches = this.store.getState().lastUsedWorkbenches

    // empty array means all workbenches
    if (!availableWorkbenches.length) {
      availableWorkbenches = [...favoriteWorkbenches.keys()]
    } else {
      availableWorkbenches = [...favoriteWorkbenches.keys()].filter((workbench) =>
        availableWorkbenches.includes(workbench)
      )
    }

    const maxCountWorkbench: [Workbench | undefined, number] = [undefined, 0]
    for (const workbench of availableWorkbenches) {
      const timestamp = favoriteWorkbenches.get(workbench) ?? 0
      if (timestamp > maxCountWorkbench[1]) {
        maxCountWorkbench[0] = workbench
        maxCountWorkbench[1] = timestamp
      }
    }

    return maxCountWorkbench[0]
  }
}
