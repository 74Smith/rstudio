import { useContext, useMemo } from "react"
import { create, useStore } from "zustand"
import { createJSONStorage, persist } from "zustand/middleware"
import z from "zod"
import { LauncherStoreContext } from "./launcher_store_provider"
import {
  getAvailableClusters,
  getAvailableImages,
  getDefaultImage,
  getDefaultProfile,
  getDefaultQueue,
  getPlacementConstraints,
  getResourceLimits,
  resourceUnits,
  validateInput
} from "./utils"
import { Positron, RStudio, VSCode, Workbenches, workbenchName, type Workbench } from "@/lib/workbenches"
import type { ZodRecentProjectMultiId, ZodSession } from "@/lib/api/schemas"
import {
  zodSchemaLaunchSpec,
  type ZodCluster,
  type ZodGetInfoResult,
  type ZodLaunchSpec,
  type ZodPlacementConstraint,
  type ZodResourceLimit,
  type ZodResourceProfile,
  type ZodWorkbenchDefaults
} from "@/lib/api/launcher_schemas"
import { useCredentials } from "@/credentials/use_credentials"

export interface LauncherData {
  userSpec: Partial<ZodLaunchSpec>
  project?: Pick<ZodRecentProjectMultiId, "id" | "ids" | "name" | "path" | "workbenches" | "last_editor">
  session?: Pick<ZodSession, "id" | "launch_parameters" | "url" | "workbench">
  workbenches: Workbench[]
  workbench?: Workbench
  defaultNames: Map<Workbench, string>
  lastUsedImages: Record<string, string | undefined>
  lastUsedWorkbenches: Map<Workbench, number | undefined>
}

export type LauncherState = {
  open: boolean
} & LauncherData

export interface LauncherActions {
  setLauncherSession: (session: Pick<ZodSession, "id" | "launch_parameters" | "url" | "workbench"> | undefined) => void
  setLauncherProject: (
    project: Pick<ZodRecentProjectMultiId, "id" | "ids" | "name" | "path" | "workbenches" | "last_editor"> | undefined
  ) => void
  clearLauncherOptions: () => void
  clearUserLaunchSpec: () => void
  setDefaultNames: (names: Map<Workbench, string>) => void
  setLauncherOpen: (open: boolean) => void
  setLastUsedImage: (cluster: string, image: string) => void
  setLastUsedWorkbench: (workbench: Workbench, ts: number) => void

  setWorkbenches: (workbenches: Workbench[]) => void
  setWorkbench: (workbench: Workbench | undefined) => void

  setName: (name?: string) => void
  setCluster: (clusterName: string) => void
  setImage: (imageName?: string) => void
  setQueue: (queueName: string) => void
  setProfile: (profileName: string) => void

  setResourceLimit: (limit: ZodResourceLimit) => void
  setPlacementConstraint: (constraint: ZodPlacementConstraint) => void
  clearResourceLimit: (type: string) => void
  clearPlacementConstraint: (name: string) => void

  setAwsRole: (role?: string) => void
  setDatabricksInstance: (instance?: string) => void
  setSnowflakeInfo: (account?: string, role?: string) => void
}

export type LauncherStore = LauncherState & LauncherActions

export const createLauncherStore = () =>
  create<LauncherStore>()(
    persist(
      (set) => ({
        userSpec: {},
        project: undefined,
        session: undefined,
        workbenches: [],
        workbench: undefined,
        defaultNames: new Map(),
        open: false,
        lastUsedImages: {},
        lastUsedWorkbenches: new Map(),
        setLauncherSession: (session) =>
          set(() => {
            // resuming has special behavior for RStudio sessions:
            // restrict workbenches and auto-set to RStudio workbench
            const workbench = session?.workbench === RStudio ? RStudio : undefined
            const workbenches: Workbench[] = session?.workbench === RStudio ? [RStudio] : []
            const result: Partial<LauncherState> = { session, project: undefined, workbench, workbenches }
            if (session?.launch_parameters) {
              try {
                const sessionSpec = zodSchemaLaunchSpec.parse(session.launch_parameters)
                result.userSpec = sessionSpec
              } catch (_err) {
                // ignore invalid launch parameters
              }
            }
            return result
          }),
        setLauncherProject: (project) =>
          set(() => {
            // For RStudio projects specifically, all four workbenches are allowed
            // because JupyterLab, Positron, and VS Code can all open arbitrary folders
            //
            // For any other project, RStudio is restricted because RStudio requires a .Rproj file in
            // order to open correctly
            const workbenches = new Set<Workbench>([Positron, VSCode, RStudio])
            if (!project?.workbenches.includes(RStudio)) {
              workbenches.delete(RStudio)
            }
            // select a sensible default workbench from the list of available workbenches
            // or fallback to Positron (which is the best one)
            const workbench =
              project?.last_editor && workbenches.has(project.last_editor)
                ? project.last_editor
                : (project?.workbenches.at(0) ?? Positron)
            return { project, session: undefined, workbench, workbenches: Array.from(workbenches) }
          }),
        // clears all user-dependent choices in the launcher store
        clearLauncherOptions: () =>
          set(() => ({
            project: undefined,
            session: undefined,
            workbench: undefined,
            workbenches: [],
            userSpec: {}
          })),
        clearUserLaunchSpec: () => set(() => ({ userSpec: {} })),
        setDefaultNames: (defaultNames) => set(() => ({ defaultNames: new Map(defaultNames) })),
        setLauncherOpen: (open) => set(() => ({ open })),
        setLastUsedImage: (cluster, image) =>
          set((state) => ({
            lastUsedImages: {
              ...state.lastUsedImages,
              [cluster]: image
            }
          })),
        setLastUsedWorkbench: (workbench, ts) =>
          set((state) => {
            const wbs = new Map(state.lastUsedWorkbenches)
            wbs.set(workbench, ts)
            return { lastUsedWorkbenches: wbs }
          }),

        setWorkbenches: (workbenches) => set(() => ({ workbenches })),
        setWorkbench: (workbench) => set(() => ({ workbench })),

        setName: (name) => set((state) => ({ userSpec: { ...state.userSpec, name } })),
        setCluster: (clusterName) => set((state) => ({ userSpec: { ...state.userSpec, cluster: clusterName } })),
        setImage: (imageName) =>
          set((state) => ({
            userSpec: { ...state.userSpec, container_image: imageName, container_images: imageName ? [imageName] : [] }
          })),
        setQueue: (queueName) => set((state) => ({ userSpec: { ...state.userSpec, queues: [queueName] } })),
        setProfile: (profileName) =>
          set((state) => ({ userSpec: { ...state.userSpec, resource_profile: profileName } })),
        setResourceLimit: (limit: ZodResourceLimit) =>
          set((state) => {
            const index = (state.userSpec.resource_limits ?? []).findIndex((lim) => lim.type === limit.type)
            if (index === -1) {
              return {
                userSpec: { ...state.userSpec, resource_limits: [...(state.userSpec.resource_limits ?? []), limit] }
              }
            }
            return {
              userSpec: {
                ...state.userSpec,
                resource_limits: (state.userSpec.resource_limits ?? []).with(index, limit)
              }
            }
          }),
        setPlacementConstraint: (constraint: ZodPlacementConstraint) =>
          set((state) => {
            const index = (state.userSpec.placement_constraints ?? []).findIndex(
              (constr) => constr.name === constraint.name
            )
            if (index === -1) {
              return {
                userSpec: {
                  ...state.userSpec,
                  placement_constraints: [...(state.userSpec.placement_constraints ?? []), constraint]
                }
              }
            }
            return {
              userSpec: {
                ...state.userSpec,
                placement_constraints: (state.userSpec.placement_constraints ?? []).with(index, constraint)
              }
            }
          }),
        clearResourceLimit: (type: string) =>
          set((state) => {
            const index = (state.userSpec.resource_limits ?? []).findIndex((lim) => lim.type === type)
            if (index === -1) {
              // do nothing if not found
              return {}
            }
            return {
              userSpec: {
                ...state.userSpec,
                resource_limits: (state.userSpec.resource_limits ?? []).toSpliced(index, 1)
              }
            }
          }),
        clearPlacementConstraint: (name: string) =>
          set((state) => {
            const index = (state.userSpec.placement_constraints ?? []).findIndex((constr) => constr.name === name)
            if (index === -1) {
              // do nothing if not found
              return {}
            }
            return {
              userSpec: {
                ...state.userSpec,
                placement_constraints: (state.userSpec.placement_constraints ?? []).toSpliced(index, 1)
              }
            }
          }),
        setAwsRole: (role) =>
          set((state) => ({
            userSpec: { ...state.userSpec, aws_role: role }
          })),
        setDatabricksInstance: (instance) =>
          set((state) => ({
            userSpec: { ...state.userSpec, databricks_instance: instance }
          })),
        setSnowflakeInfo: (account, role) =>
          set((state) => ({
            userSpec: { ...state.userSpec, snowflake_account: account, snowflake_role: role }
          }))
      }),
      {
        name: "launcher-store",
        // Limit which properties are persisted
        partialize: (state) => ({
          lastUsedImages: state.lastUsedImages,
          lastUsedWorkbenches: state.lastUsedWorkbenches
        }),
        storage: createJSONStorage(() => localStorage, {
          reviver: (key, value) => {
            const wbSchema = z.tuple([z.enum(Workbenches), z.number()]).array()
            switch (key) {
              case "lastUsedWorkbenches": {
                try {
                  return new Map(wbSchema.parse(value))
                } catch (_err) {
                  return new Map()
                }
              }
            }
            return value
          },
          replacer: (key, value) => {
            switch (key) {
              case "lastUsedWorkbenches": {
                return Array.from((value as Map<Workbench, number>).entries())
              }
            }
            return value
          }
        })
      }
    )
  )

/**
 * Hook to access the projects table store.
 */
export const useLauncherStore = <T>(selector: (state: LauncherStore) => T) => {
  const store = useContext(LauncherStoreContext)

  if (store === undefined) {
    throw new Error("useLauncherStore must be used within a LauncherStoreProvider")
  }

  return useStore(store, selector)
}

export function useWorkbenches(info: Pick<ZodGetInfoResult, "workbenches">): Workbench[] {
  const workbenches = useLauncherStore((state) => state.workbenches)
  return useMemo(() => {
    const defaultWorkbenches = new Set(
      Object.entries(info.workbenches)
        .filter(([, defaults]) => defaults?.lang)
        .map(([name]) => name) as Workbench[]
    )

    return workbenches.length
      ? workbenches.filter((wb) => defaultWorkbenches.has(wb))
      : Array.from(defaultWorkbenches.values())
  }, [workbenches, info])
}

// it is possible that there is no selected workbench initially
export function useWorkbench(info: Pick<ZodGetInfoResult, "workbenches">): Workbench | undefined {
  const workbenches = useWorkbenches(info)
  const favoriteWorkbench = useFavoriteWorkbench(workbenches)
  const workbench = useLauncherStore((state) => state.workbench) ?? favoriteWorkbench ?? Positron

  // enforce a workbench that is within the allowed workbenches on the store
  if (workbenches.includes(workbench)) {
    return workbench
  }

  if (favoriteWorkbench && workbenches.includes(favoriteWorkbench)) {
    return favoriteWorkbench
  }

  return undefined
}

export function useFavoriteWorkbench(availableWorkbenches: Workbench[] = []): Workbench | undefined {
  const favoriteWorkbenches = useLauncherStore((state) => state.lastUsedWorkbenches)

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

function useName(): string | undefined {
  const name = useLauncherStore((state) => state.userSpec.name)
  return name
}

function useCluster(info: Pick<ZodGetInfoResult, "clusters">, workbench?: Workbench): ZodCluster | undefined {
  const availableClusters = getAvailableClusters(info, workbench)
  const clusterName = useLauncherStore((state) => state.userSpec.cluster)
  return availableClusters.find((cluster) => cluster.name === clusterName)
}

function useImage(workbench?: Workbench, cluster?: ZodCluster): string | undefined {
  const availableImages = getAvailableImages(workbench, cluster)
  const image = useLauncherStore((state) => state.userSpec.container_image)

  const session = useLauncherStore((state) => state.session)
  const lastUsedImages = useLauncherStore((state) => state.lastUsedImages)

  if (!cluster) {
    return
  }

  // no container support means no image is possible
  if (!cluster.supportsContainers) {
    return
  }

  const isAvailable = (image: string): boolean => {
    // allowUnknownImages means any image is always allowed, so skip the availability check
    return cluster.allowUnknownImages || !!availableImages.find((img) => img.image === image)
  }

  // attempt to get the spec image
  let result: string | undefined = image
  if (result && isAvailable(result)) {
    return result
  }

  // attempt to get the session image
  result = session?.launch_parameters?.container_image
  if (result && isAvailable(result)) {
    return result
  }

  // attempt to get the last used image
  result = lastUsedImages[cluster.name]
  if (result && isAvailable(result)) {
    return result
  }
}

function useQueue(cluster?: ZodCluster): string | undefined {
  const queues = cluster?.queues
  const queue = useLauncherStore((state) => state.userSpec.queues?.at(0))

  // return undefined if nothing has been set
  if (!queue) {
    return queue
  }

  // return early if queue is not in cluster queues
  if (!queues?.includes(queue)) {
    return
  }

  return queue
}

function useProfile(cluster?: ZodCluster): ZodResourceProfile | undefined {
  const profiles = (cluster?.resourceProfiles ?? []).filter((prof) => prof.validationErrors.length === 0)
  const profileName = useLauncherStore((state) => state.userSpec.resource_profile)

  if (!cluster) {
    return
  }

  // profile could be undefined - which falls back to default
  if (!profileName) {
    return
  }

  const found = profiles.find((prof) => profileName === prof.name)
  if (found) {
    return found
  }

  // fall back to first valid profile
  return profiles.find((prof) => prof.validationErrors.length === 0)
}

export function useResourceLimits(cluster?: ZodCluster, profile?: ZodResourceProfile): ZodResourceLimit[] {
  const specLimits = useLauncherStore((state) => state.userSpec.resource_limits) ?? []

  if (!cluster) {
    return specLimits
  }

  const resourceLimits = getResourceLimits(cluster, profile)

  // for undefined profiles or any profile that isn't "custom", only return the
  // cluster limits and skip merging over any values from the spec
  // the only time the user can make changes are when there are no profiles or
  // when they have selected the "custom" profile
  if (!profile || profile.name !== "custom") {
    return resourceLimits
  }

  for (const specLimit of specLimits) {
    const newLimit = resourceLimits.find((limit) => limit.type === specLimit.type)
    if (!newLimit) {
      continue
    }

    newLimit.value = specLimit.value
  }

  return resourceLimits
}

function usePlacementConstraints(cluster?: ZodCluster, profile?: ZodResourceProfile): ZodPlacementConstraint[] {
  const specConstraints = useLauncherStore((state) => state.userSpec.placement_constraints) ?? []

  if (!cluster) {
    return specConstraints
  }

  const placementConstraints = getPlacementConstraints(cluster, profile)

  if (!profile || profile.name !== "custom") {
    return placementConstraints
  }

  for (const specConstr of specConstraints) {
    const existingConstr = placementConstraints.find((constr) => constr.name === specConstr.name)
    if (!existingConstr) {
      continue
    }

    existingConstr.value = specConstr.value
  }

  return placementConstraints
}

// it is possible that the config presents no usable workbenches
export function useDefaultWorkbench(info: Pick<ZodGetInfoResult, "workbenches">): Workbench | undefined {
  const workbenches = useLauncherStore((state) =>
    state.workbenches.length
      ? state.workbenches.filter((wb) => {
          const wbDefaults = info.workbenches[wb]
          if (!wbDefaults) {
            return false
          }
          return wbDefaults.lang?.available
        })
      : // the zod record has `Workbench` keys, but the `entries` function always casts keys to string
        (Object.entries(info.workbenches) as [Workbench, ZodWorkbenchDefaults | undefined][])
          .filter(([, wbDefaults]) => wbDefaults?.lang?.available)
          .map(([wb]) => wb)
  )

  const favoriteWorkbench = useFavoriteWorkbench(workbenches)
  const specWorkbench = useLauncherStore((state) => state.workbench)

  return specWorkbench ?? favoriteWorkbench
}

export function useDefaultName(info: Pick<ZodGetInfoResult, "workbenches">, workbench?: Workbench): string {
  const session = useLauncherStore((state) => state.session)
  const workbenches = useWorkbenches(info)
  const defaultNames = useLauncherStore((state) => state.defaultNames)
  if (session?.launch_parameters?.name) {
    return session.launch_parameters.name
  }

  if (!workbench) {
    return "New Session"
  }

  if (workbenches.length && defaultNames.size) {
    const defaultName = defaultNames.get(workbench)
    if (defaultName) {
      return defaultName
    }
  }
  return `${workbenchName(workbench)} Session`
}

function useDefaultCluster(
  info: Pick<ZodGetInfoResult, "workbenches" | "clusters">,
  workbench?: Workbench
): ZodCluster | undefined {
  // precedence for default cluster: session launch spec > workbench default
  const sessionCluster = useLauncherStore((state) => state.session?.launch_parameters?.cluster)
  const wbDefaultCluster = workbench ? info.workbenches[workbench]?.default_cluster : undefined

  const availableClusters = getAvailableClusters(info, workbench)

  // no session cluster or workbench default cluster from config - return first available
  if (!sessionCluster && !wbDefaultCluster) {
    return availableClusters.at(0)
  }

  // start by searching clusters for the session cluster if it's there
  let found = sessionCluster ? availableClusters.find((cluster) => cluster.name === sessionCluster) : undefined

  // attempt to fall back to the wbDefaultCluster if it exists
  if (!found && wbDefaultCluster) {
    found = availableClusters.find((cluster) => cluster.name === wbDefaultCluster)
  }

  // fall back to the first available cluster
  if (!found) {
    return availableClusters.at(0)
  }

  return found
}

export function useLaunchSpec(
  info: Pick<ZodGetInfoResult, "workbenches" | "clusters">,
  workbench?: Workbench
): ZodLaunchSpec {
  const spec = useLauncherStore((state) => state.userSpec)

  const name = useName()
  const defaultName = useDefaultName(info, workbench)

  const defaultCluster = useDefaultCluster(info, workbench)
  const cluster = useCluster(info, workbench) ?? defaultCluster

  const image = useImage(workbench, cluster)
  const defaultImage = getDefaultImage(info, workbench, cluster)

  const queue = useQueue(cluster)
  const defaultQueue = getDefaultQueue(cluster)

  const defaultProfile = getDefaultProfile(cluster)
  const profile = useProfile(cluster) ?? defaultProfile

  const resourceLimits = useResourceLimits(cluster, profile)
  const placementConstraints = usePlacementConstraints(cluster, profile)

  const result: ZodLaunchSpec = {
    name: name ?? defaultName,
    cluster: cluster?.name ?? defaultCluster?.name ?? "",
    container_image: image ?? defaultImage ?? "",
    default_image: defaultImage ?? "",
    container_images: [image ?? defaultImage ?? ""],
    placement_constraints: [...placementConstraints],
    queues: [queue ?? defaultQueue ?? ""],
    resource_limits: [...resourceLimits],
    resource_profile: profile?.name ?? defaultProfile?.name
  }

  if (spec.aws_role) {
    result.aws_role = spec.aws_role
  }
  if (spec.databricks_instance) {
    result.databricks_instance = spec.databricks_instance
  }
  if (spec.snowflake_account && spec.snowflake_role) {
    result.snowflake_account = spec.snowflake_account
    result.snowflake_role = spec.snowflake_role
  }

  return result
}

export function useValidateLaunchSpec(info: ZodGetInfoResult, workbench?: Workbench) {
  // validate directly off the data in the spec stored by the store
  const {
    name,
    cluster: clusterName,
    container_image: image,
    resource_profile: profileName,
    resource_limits: resourceLimits,
    placement_constraints: placementConstraints
  } = useLaunchSpec(info, workbench)

  const cluster = getAvailableClusters(info, workbench).find((cluster) => cluster.name === clusterName)
  const profile = cluster?.resourceProfiles.find((profile) => profile.name === profileName)

  const errors: [string, string][] = []
  if (!name) {
    errors.push(["session name", "A session name is required"])
  }

  if (!cluster) {
    errors.push(["cluster", "a cluster must be specified"])
    return errors
  }

  const allLimits = [...(cluster.resourceLimits ?? []), ...(profile?.limits ?? [])]

  for (const limit of resourceLimits) {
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

  if (placementConstraints.length) {
    const allPlacementConstraints = new Map(
      [...(cluster.placementConstraints ?? []), ...placementConstraints].map((constr) => [constr.name, constr])
    )
    for (const constraint of placementConstraints) {
      if (!allPlacementConstraints.has(constraint.name)) {
        errors.push([
          constraint.name,
          "additional placement constraint has been added which is not in the cluster spec"
        ])
        continue
      }
    }
  }

  if (cluster.supportsContainers && !image) {
    errors.push(["container image", `a container image must be specified for cluster "${cluster.name}"`])
  }

  return errors
}

export function useCanStartSession(info: ZodGetInfoResult, workbench?: Workbench) {
  const errors = useValidateLaunchSpec(info, workbench)
  const credentials = useCredentials()
  const spec = useLauncherStore((state) => state.userSpec)

  if (!workbench) {
    return false
  }

  if (errors.length) {
    return false
  }

  const wbDefaults = info.workbenches[workbench]
  // this has to exist otherwise it's as if the workbench is not configured
  // we require that `lang` is `true`
  if (!wbDefaults) {
    return false
  }
  if (!wbDefaults.lang) {
    return false
  }

  if (!wbDefaults.lang.available) {
    return false
  }

  // check insecure context policy
  if (!wbDefaults.allow_insecure_context && !window.isSecureContext) {
    return false
  }

  const credList: [string | undefined, (typeof credentials)[keyof typeof credentials]][] = [
    [spec.aws_role, credentials.aws],
    [spec.databricks_instance, credentials.databricks],
    [credentials.snowflake.getSnowflakeCredUid(spec.snowflake_account, spec.snowflake_role), credentials.snowflake]
  ]

  for (const [cred, provider] of credList) {
    if (!cred || !provider.use) {
      continue
    }
    if (!provider.canUse(cred)) {
      return false
    }
  }

  return true
}
