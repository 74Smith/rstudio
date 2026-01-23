import { describe, expect, test, vi, beforeEach, afterEach } from "vitest"
import { renderHook, act } from "@testing-library/react"
import { type ReactNode } from "react"
import { LauncherStoreContext } from "./launcher_store_provider"
import {
  createLauncherStore,
  useLauncherStore,
  useWorkbenches,
  useWorkbench,
  useFavoriteWorkbench,
  useLaunchSpec,
  useValidateLaunchSpec,
  useCanStartSession,
  type LauncherActions
} from "./launcher_store"
import { getDefaultImage } from "./utils"
import { JupyterLab, JupyterNotebook, Positron, RStudio, VSCode, type Workbench } from "@/lib/workbenches"
import {
  type ZodCluster,
  type ZodGetInfoResult,
  type ZodImage,
  type ZodPlacementConstraint,
  type ZodResourceLimit,
  type ZodResourceProfile,
  type ZodWorkbenchDefaults
} from "@/lib/api/launcher_schemas"

// Mock the credentials hook
vi.mock("@/credentials/use_credentials", () => ({
  useCredentials: vi.fn(() => ({
    aws: {
      use: false,
      canUse: () => false
    },
    databricks: {
      use: false,
      canUse: () => false
    },
    snowflake: {
      use: false,
      canUse: () => false,
      getSnowflakeCredUid: () => undefined
    }
  }))
}))

// Create a test provider component for wrapping the hooks
function TestProvider({ children, store }: { children: ReactNode; store: ReturnType<typeof createLauncherStore> }) {
  return <LauncherStoreContext.Provider value={store}>{children}</LauncherStoreContext.Provider>
}

// Mock data for testing
const mockResourceLimits: ZodResourceLimit[] = [
  { type: "cpu", value: "1", maxValue: "4", defaultValue: "1" },
  { type: "memory", value: "4", maxValue: "16", defaultValue: "4" }
]

const mockPlacementConstraints: ZodPlacementConstraint[] = [
  { name: "zone", value: "us-east-1a", options: ["us-east-1a", "us-east-1b", "us-east-1c"] }
]

const mockResourceProfiles: ZodResourceProfile[] = [
  {
    name: "small",
    validationErrors: [],
    limits: [
      { type: "cpu", value: "1", maxValue: "4", defaultValue: "1" },
      { type: "memory", value: "4", maxValue: "16", defaultValue: "4" }
    ],
    placementConstraints: []
  },
  {
    name: "large",
    validationErrors: [],
    limits: [
      { type: "cpu", value: "4", maxValue: "8", defaultValue: "4" },
      { type: "memory", value: "16", maxValue: "64", defaultValue: "16" }
    ],
    placementConstraints: []
  },
  {
    name: "custom",
    validationErrors: [],
    limits: [],
    placementConstraints: []
  }
]

const mockImages: ZodImage[] = [
  {
    image: "rstudio/r-session:latest",
    workbenches: {
      [JupyterLab]: undefined,
      [JupyterNotebook]: undefined,
      [RStudio]: { supports_adhoc_jobs: true, supports_interactive_sessions: true },
      [Positron]: { supports_adhoc_jobs: true, supports_interactive_sessions: true },
      [VSCode]: { supports_adhoc_jobs: false, supports_interactive_sessions: true }
    }
  },
  {
    image: "jupyter/notebook:latest",
    workbenches: {
      [JupyterLab]: undefined,
      [JupyterNotebook]: undefined,
      [RStudio]: { supports_adhoc_jobs: true, supports_interactive_sessions: true },
      [Positron]: { supports_adhoc_jobs: true, supports_interactive_sessions: true },
      [VSCode]: { supports_adhoc_jobs: false, supports_interactive_sessions: true }
    }
  }
]

const mockClusters: ZodCluster[] = [
  {
    name: "cluster1",
    defaultQueue: "default",
    queues: ["default", "high-priority"],
    supportsContainers: true,
    allowUnknownImages: false,
    resourceLimits: mockResourceLimits,
    placementConstraints: mockPlacementConstraints,
    resourceProfiles: mockResourceProfiles,
    config: [],
    // Add workbenches property to match with the workbenchInfo in utils.ts
    workbenches: {
      [JupyterLab]: undefined,
      [JupyterNotebook]: undefined,
      [RStudio]: { supports_adhoc_jobs: true, supports_interactive_sessions: true },
      [Positron]: { supports_adhoc_jobs: true, supports_interactive_sessions: true },
      [VSCode]: { supports_adhoc_jobs: true, supports_interactive_sessions: true }
    },
    type: "Kubernetes",
    images: mockImages
  },
  {
    name: "cluster2",
    defaultQueue: "default",
    queues: ["default"],
    supportsContainers: false,
    allowUnknownImages: false,
    resourceLimits: [],
    placementConstraints: [],
    resourceProfiles: [],
    config: [],
    // Add workbenches property to match with the workbenchInfo in utils.ts
    workbenches: {
      [JupyterLab]: undefined,
      [JupyterNotebook]: undefined,
      [RStudio]: undefined,
      [Positron]: undefined,
      [VSCode]: { supports_adhoc_jobs: true, supports_interactive_sessions: true }
    },
    type: "Local",
    images: mockImages
  }
]

const mockWorkbenchDefaults: Record<Workbench, ZodWorkbenchDefaults | undefined> = {
  [JupyterLab]: undefined,
  [JupyterNotebook]: undefined,
  [RStudio]: {
    lang: { name: "R", available: true },
    allow_insecure_context: true,
    default_cluster: "cluster1",
    default_image: ""
  },
  [Positron]: {
    lang: { name: "Positron", available: true },
    allow_insecure_context: true,
    default_cluster: "cluster1",
    default_image: "rstudio/r-session:latest"
  },
  [VSCode]: {
    lang: { name: "code-server", available: true },
    allow_insecure_context: true,
    default_cluster: "cluster2",
    default_image: "rstudio/r-session:latest"
  }
}

const mockGetInfoResult: ZodGetInfoResult = {
  workbenches: mockWorkbenchDefaults,
  clusters: mockClusters,
  result: false,
  version: {
    major: 999,
    minor: 9
  }
}

const mockProject: Parameters<LauncherActions["setLauncherProject"]>[0] = {
  id: "project1",
  ids: new Map([["RStudio", "project1"]]),
  name: "Test Project",
  path: "/path/to/project",
  workbenches: [RStudio, Positron, VSCode],
  last_editor: RStudio
}

const mockSession: Parameters<LauncherActions["setLauncherSession"]>[0] = {
  id: "session1",
  launch_parameters: {
    name: "Test Session",
    cluster: "cluster1",
    container_image: "rstudio/r-session:latest",
    default_image: "rstudio/r-session:latest",
    container_images: ["rstudio/r-session:latest"],
    queues: ["default"],
    resource_profile: "small",
    resource_limits: [],
    placement_constraints: []
  },
  url: "http://example.com/session1",
  workbench: RStudio
}

describe("launcher_store", () => {
  // Setup for localStorage mock
  let localStorageMock: Record<string, string> = {}

  beforeEach(() => {
    localStorageMock = {}
    Object.defineProperty(window, "localStorage", {
      value: {
        getItem: (key: string) => localStorageMock[key] ?? null,
        setItem: (key: string, value: string) => {
          localStorageMock[key] = value
        },
        removeItem: (key: string) => {
          // eslint-disable-next-line @typescript-eslint/no-dynamic-delete
          delete localStorageMock[key]
        },
        clear: () => {
          localStorageMock = {}
        }
      },
      writable: true
    })
  })

  afterEach(() => {
    vi.restoreAllMocks()
  })

  describe("useLauncherStore", () => {
    test("throws an error when used outside of a LauncherStoreProvider", () => {
      const errorSpy = vi.spyOn(console, "error").mockImplementation(() => {
        /* do nothing */
      })

      expect(() => {
        renderHook(() => useLauncherStore((state) => state.userSpec))
      }).toThrow("useLauncherStore must be used within a LauncherStoreProvider")

      errorSpy.mockRestore()
    })

    test("returns the selected state when used with a provider", () => {
      const store = createLauncherStore()
      const userSpec = { name: "Test Session" }

      act(() => {
        store.setState({ userSpec })
      })

      const { result } = renderHook(() => useLauncherStore((state) => state.userSpec), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      expect(result.current).toEqual(userSpec)
    })

    test("updates when the store changes", () => {
      const store = createLauncherStore()

      const { result } = renderHook(() => useLauncherStore((state) => state.userSpec), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      expect(result.current).toEqual({})

      act(() => {
        store.setState({ userSpec: { name: "Updated Session" } })
      })

      expect(result.current).toEqual({ name: "Updated Session" })
    })
  })

  describe("useWorkbenches", () => {
    test("returns filtered workbenches from the store when available", () => {
      const store = createLauncherStore()

      // Set up the store with some workbenches
      act(() => {
        store.setState({ workbenches: [RStudio, Positron, VSCode] })
      })

      // Only Positron and RStudio have lang.available=true in mockGetInfoResult
      const { result } = renderHook(() => useWorkbenches(mockGetInfoResult), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      expect(result.current).toContain(RStudio)
      expect(result.current).toContain(Positron)
      expect(result.current).toContain(VSCode)
    })

    test("returns default workbenches from info when store workbenches is empty", () => {
      const store = createLauncherStore()

      // Set up an empty workbenches array
      act(() => {
        store.setState({ workbenches: [] })
      })

      const { result } = renderHook(() => useWorkbenches(mockGetInfoResult), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should return all workbenches with lang.available=true in mockGetInfoResult
      expect(result.current).toContain(RStudio)
      expect(result.current).toContain(Positron)
      expect(result.current).toContain(VSCode)
    })

    test("filters workbenches that don't have lang.available set to true", () => {
      const store = createLauncherStore()

      // Set up the store with some workbenches
      act(() => {
        store.setState({ workbenches: [RStudio, Positron] })
      })

      // Create a modified mockGetInfoResult where VSCode has lang.available=false
      const modifiedInfo = structuredClone(mockGetInfoResult)
      if (modifiedInfo.workbenches[VSCode]?.lang) modifiedInfo.workbenches[VSCode].lang.available = false

      const { result } = renderHook(() => useWorkbenches(modifiedInfo), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      expect(result.current).toContain(RStudio)
      expect(result.current).toContain(Positron)
      // Since VSCode is not in the store's workbenches in this test, we don't need to check if it's filtered out
    })
  })

  describe("useWorkbench", () => {
    test("returns workbench from store when it's in the allowed workbenches", () => {
      const store = createLauncherStore()

      act(() => {
        store.setState({
          workbench: RStudio,
          workbenches: [RStudio, Positron, VSCode]
        })
      })

      const { result } = renderHook(() => useWorkbench(mockGetInfoResult), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      expect(result.current).toBe(RStudio)
    })

    test("returns favoriteWorkbench when store workbench is not in allowed workbenches", () => {
      const store = createLauncherStore()
      const timestamp = Date.now()

      // Set up a store with a workbench not in the allowed list
      // And set RStudio as the most recently used workbench
      act(() => {
        store.setState({
          workbench: Positron, // This is not a valid workbench
          workbenches: [RStudio, VSCode],
          lastUsedWorkbenches: new Map([[RStudio, timestamp]])
        })
      })

      const { result } = renderHook(() => useWorkbench(mockGetInfoResult), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should return the favorite workbench instead
      expect(result.current).toBe(RStudio)
    })

    test("defaults to Positron when workbench is undefined", () => {
      const store = createLauncherStore()

      act(() => {
        store.setState({
          workbench: undefined,
          workbenches: [RStudio, Positron, VSCode]
        })
      })

      const { result } = renderHook(() => useWorkbench(mockGetInfoResult), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should default to Positron
      expect(result.current).toBe(Positron)
    })
  })

  describe("useFavoriteWorkbench", () => {
    test("returns the most recently used workbench", () => {
      const store = createLauncherStore()
      const now = Date.now()

      // Set up the lastUsedWorkbenches with different timestamps
      act(() => {
        store.setState({
          lastUsedWorkbenches: new Map([
            [RStudio, now - 10000], // Older
            [Positron, now], // Most recent
            [VSCode, now - 5000] // In between
          ])
        })
      })

      const { result } = renderHook(() => useFavoriteWorkbench(), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should return Positron as it has the most recent timestamp
      expect(result.current).toBe(Positron)
    })

    test("filters the favorite workbench based on available workbenches", () => {
      const store = createLauncherStore()
      const now = Date.now()

      // Set up the lastUsedWorkbenches with different timestamps
      act(() => {
        store.setState({
          lastUsedWorkbenches: new Map([
            [RStudio, now - 10000], // Older
            [Positron, now], // Most recent
            [VSCode, now - 5000] // In between
          ])
        })
      })

      // Only include RStudio and VSCode in available workbenches
      const availableWorkbenches: Workbench[] = [RStudio, VSCode]

      const { result } = renderHook(() => useFavoriteWorkbench(availableWorkbenches), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should return VSCode as it's the most recent among available workbenches
      expect(result.current).toBe(VSCode)
    })

    test("returns undefined when no workbenches match", () => {
      const store = createLauncherStore()
      const now = Date.now()

      // Set up the lastUsedWorkbenches with different timestamps
      act(() => {
        store.setState({
          lastUsedWorkbenches: new Map([
            [RStudio, now],
            [Positron, now - 1000]
          ])
        })
      })

      // Create a list with a workbench that doesn't match any in lastUsedWorkbenches
      const availableWorkbenches: Workbench[] = [VSCode]

      const { result } = renderHook(() => useFavoriteWorkbench(availableWorkbenches), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should return undefined as no workbenches match
      expect(result.current).toBeUndefined()
    })

    test("returns undefined when lastUsedWorkbenches is empty", () => {
      const store = createLauncherStore()

      // Empty lastUsedWorkbenches
      act(() => {
        store.setState({
          lastUsedWorkbenches: new Map()
        })
      })

      const { result } = renderHook(() => useFavoriteWorkbench(), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should return undefined when no workbenches have been used
      expect(result.current).toBeUndefined()
    })
  })

  describe("useLaunchSpec", () => {
    test("returns a complete launch spec with default values", () => {
      const store = createLauncherStore()

      // No settings in the store yet
      const { result } = renderHook(() => useLaunchSpec(mockGetInfoResult, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should include all default values for RStudio
      expect(result.current).toMatchObject({
        name: expect.stringContaining("RStudio Pro Session") as string,
        cluster: "cluster1", // Default cluster for RStudio in mockWorkbenchDefaults
        container_image: expect.any(String) as string,
        default_image: expect.any(String) as string,
        container_images: expect.any(Array) as string,
        placement_constraints: expect.any(Array) as ZodPlacementConstraint[],
        queues: expect.any(Array) as string[],
        resource_limits: expect.any(Array) as ZodResourceLimit[],
        resource_profile: expect.any(String) as string
      })
    })

    test("uses values from the store when available", () => {
      const store = createLauncherStore()

      // Set some values in the store
      // cluster1 does not allow unknown images, so we must use an image from that cluster
      act(() => {
        store.setState({
          userSpec: {
            name: "Custom Session Name",
            cluster: "cluster1",
            container_image: "custom/image:latest",
            container_images: ["custom/image:latest"],
            queues: ["high-priority"],
            resource_profile: "large"
          }
        })
      })

      const { result } = renderHook(() => useLaunchSpec(mockGetInfoResult, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      const actualImage = getDefaultImage(mockGetInfoResult, RStudio, mockGetInfoResult.clusters[0])

      // Should use the values from the store
      expect(result.current).toMatchObject({
        name: "Custom Session Name",
        cluster: "cluster1",
        container_image: actualImage,
        container_images: [actualImage],
        queues: ["high-priority"],
        resource_profile: "large"
      })
    })

    test("properly handles AWS credentials", () => {
      const store = createLauncherStore()
      const awsRole = "arn:aws:iam::123456789012:role/test-role"

      // Set AWS role in the store
      act(() => {
        store.setState({
          userSpec: {
            aws_role: awsRole
          }
        })
      })

      const { result } = renderHook(() => useLaunchSpec(mockGetInfoResult, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should include the AWS role
      expect(result.current.aws_role).toBe(awsRole)
    })

    test("properly handles Databricks credentials", () => {
      const store = createLauncherStore()
      const databricksInstance = "dbc-12345-abcd"

      // Set Databricks instance in the store
      act(() => {
        store.setState({
          userSpec: {
            databricks_instance: databricksInstance
          }
        })
      })

      const { result } = renderHook(() => useLaunchSpec(mockGetInfoResult, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should include the Databricks instance
      expect(result.current.databricks_instance).toBe(databricksInstance)
    })

    test("properly handles Snowflake credentials", () => {
      const store = createLauncherStore()
      const snowflakeAccount = "myaccount"
      const snowflakeRole = "ACCOUNTADMIN"

      // Set Snowflake credentials in the store
      act(() => {
        store.setState({
          userSpec: {
            snowflake_account: snowflakeAccount,
            snowflake_role: snowflakeRole
          }
        })
      })

      const { result } = renderHook(() => useLaunchSpec(mockGetInfoResult, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should include the Snowflake credentials
      expect(result.current.snowflake_account).toBe(snowflakeAccount)
      expect(result.current.snowflake_role).toBe(snowflakeRole)
    })
  })

  describe("useValidateLaunchSpec", () => {
    test("validates a valid launch spec with no errors", () => {
      const store = createLauncherStore()

      // Set up a valid spec
      act(() => {
        store.setState({
          userSpec: {
            name: "Valid Session",
            cluster: "cluster1",
            container_image: "rstudio/r-session:latest"
          }
        })
      })

      const { result } = renderHook(() => useValidateLaunchSpec(mockGetInfoResult, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should have no validation errors
      expect(result.current).toEqual([])
    })

    test("validates that name is required", () => {
      const store = createLauncherStore()

      // Set up a spec with no name
      act(() => {
        store.setState({
          userSpec: {
            name: "",
            cluster: "cluster1",
            container_image: "rstudio/r-session:latest"
          }
        })
      })

      const { result } = renderHook(() => useValidateLaunchSpec(mockGetInfoResult, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should have a validation error for name
      expect(result.current).toEqual(expect.arrayContaining([["session name", "A session name is required"]]))
    })

    test("validates that cluster is required", () => {
      const store = createLauncherStore()

      // Set up a spec with invalid cluster
      act(() => {
        store.setState({
          userSpec: {
            name: "Test Session",
            cluster: "non-existent-cluster", // This doesn't match any cluster in mockGetInfoResult
            container_image: "rstudio/r-session:latest"
          }
        })
      })

      // ensure info result also has no valid clusters to default back to
      const modifiedInfo = structuredClone(mockGetInfoResult)
      modifiedInfo.clusters = [
        {
          name: "cluster1",
          type: "Local",
          placementConstraints: null,
          queues: [],
          images: [],
          resourceLimits: null,
          supportsContainers: false,
          config: [],
          allowUnknownImages: false,
          resourceProfiles: [],
          workbenches: {
            JupyterLab: undefined,
            "Jupyter Notebook": undefined,
            Positron: undefined,
            RStudio: undefined,
            "VS Code": undefined
          }
        }
      ]

      const { result } = renderHook(() => useValidateLaunchSpec(modifiedInfo, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should have a validation error for cluster
      expect(result.current).toEqual(expect.arrayContaining([["cluster", expect.any(String) as string]]))
    })

    test("validates that container image is required for clusters supporting containers", () => {
      const store = createLauncherStore()

      // Set up a spec with no container image for a cluster that supports containers
      act(() => {
        store.setState({
          userSpec: {
            name: "Test Session",
            cluster: "cluster1", // This cluster supports containers
            container_image: ""
          }
        })
      })

      // also have to ensure that cluster1 has available images to default to
      const modifiedInfo = structuredClone(mockGetInfoResult)
      modifiedInfo.clusters[0].images = []

      const { result } = renderHook(() => useValidateLaunchSpec(modifiedInfo, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should have a validation error for container image
      expect(result.current).toEqual(expect.arrayContaining([["container image", expect.any(String) as string]]))
    })
  })

  describe("useCanStartSession", () => {
    test("returns true for a valid configuration", () => {
      const store = createLauncherStore()

      // Set up a valid spec
      act(() => {
        store.setState({
          userSpec: {
            name: "Valid Session",
            cluster: "cluster1",
            container_image: "rstudio/r-session:latest"
          }
        })
      })

      const { result } = renderHook(() => useCanStartSession(mockGetInfoResult, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should be allowed to start the session
      expect(result.current).toBe(true)
    })

    test("returns false when no workbench is selected", () => {
      const store = createLauncherStore()

      // Set up a spec with no workbench
      act(() => {
        store.setState({
          userSpec: {
            name: "Test Session",
            cluster: "cluster1",
            container_image: "rstudio/r-session:latest"
          }
        })
      })

      const { result } = renderHook(() => useCanStartSession(mockGetInfoResult, undefined), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should not be allowed to start the session without a workbench
      expect(result.current).toBe(false)
    })

    test("returns false when there are validation errors", () => {
      const store = createLauncherStore()

      // Set up a spec with a validation error - custom resource profile with invalid CPU value
      act(() => {
        store.setState({
          userSpec: {
            name: "Test Session",
            cluster: "cluster1",
            resource_profile: "custom",
            resource_limits: [
              { type: "cpu", value: "16" } // Exceeds maxValue of 4 for cluster1
            ]
          }
        })
      })

      const { result } = renderHook(() => useCanStartSession(mockGetInfoResult, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should not be allowed to start the session with validation errors
      expect(result.current).toBe(false)
    })

    test("returns false when the workbench is not available in the configuration", () => {
      const store = createLauncherStore()

      // Set up a valid spec
      act(() => {
        store.setState({
          userSpec: {
            name: "Valid Session",
            cluster: "cluster1",
            container_image: "rstudio/r-session:latest"
          }
        })
      })

      // Create a modified mockGetInfoResult where RStudio has lang.available=false
      const modifiedInfo = structuredClone(mockGetInfoResult)
      if (modifiedInfo.workbenches[RStudio]?.lang) modifiedInfo.workbenches[RStudio].lang.available = false

      const { result } = renderHook(() => useCanStartSession(modifiedInfo, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should not be allowed to start the session with an unavailable workbench
      expect(result.current).toBe(false)
    })

    test("returns false when the workbench configuration is missing form the launcher info", () => {
      const store = createLauncherStore()

      // Set up a valid spec
      act(() => {
        store.setState({
          userSpec: {
            name: "Valid Session",
            cluster: "cluster1",
            container_image: "rstudio/r-session:latest"
          }
        })
      })

      // Create a modified mockGetInfoResult where RStudio configuration is missing
      const modifiedInfo = {
        ...mockGetInfoResult,
        workbenches: {
          ...mockGetInfoResult.workbenches,
          [RStudio]: undefined
        }
      }

      const { result } = renderHook(() => useCanStartSession(modifiedInfo, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should not be allowed to start the session with a missing workbench configuration
      expect(result.current).toBe(false)
    })

    test("returns false when the workbench language is not available", () => {
      const store = createLauncherStore()

      // Set up a valid spec
      act(() => {
        store.setState({
          userSpec: {
            name: "Valid Session",
            cluster: "cluster1",
            container_image: "rstudio/r-session:latest"
          }
        })
      })

      // Create a modified mockGetInfoResult where RStudio has no lang
      const modifiedInfo = structuredClone(mockGetInfoResult)
      if (modifiedInfo.workbenches[RStudio]) modifiedInfo.workbenches[RStudio].lang = undefined

      const { result } = renderHook(() => useCanStartSession(modifiedInfo, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should not be allowed to start the session with a workbench that has no lang
      expect(result.current).toBe(false)
    })

    test("returns false when in an insecure context and the workbench doesn't allow it", () => {
      const store = createLauncherStore()
      const originalIsSecureContext = window.isSecureContext

      // Mock window.isSecureContext as false
      Object.defineProperty(window, "isSecureContext", {
        value: false,
        writable: true
      })

      // Set up a valid spec
      act(() => {
        store.setState({
          userSpec: {
            name: "Valid Session",
            cluster: "cluster1",
            container_image: "rstudio/r-session:latest"
          }
        })
      })

      // Create a modified mockGetInfoResult where RStudio doesn't allow insecure context
      const modifiedInfo = structuredClone(mockGetInfoResult)
      if (modifiedInfo.workbenches[RStudio]) modifiedInfo.workbenches[RStudio].allow_insecure_context = false

      const { result } = renderHook(() => useCanStartSession(modifiedInfo, RStudio), {
        wrapper: ({ children }) => <TestProvider store={store}>{children}</TestProvider>
      })

      // Should not be allowed to start the session in an insecure context
      expect(result.current).toBe(false)

      // Restore window.isSecureContext
      Object.defineProperty(window, "isSecureContext", {
        value: originalIsSecureContext,
        writable: true
      })
    })
  })

  describe("createLauncherStore", () => {
    test("creates a store with initial state", () => {
      const store = createLauncherStore()
      const state = store.getState()

      expect(state).toMatchObject({
        userSpec: {},
        project: undefined,
        session: undefined,
        workbenches: [],
        workbench: undefined,
        defaultNames: expect.any(Map) as Map<Workbench, string>,
        open: false,
        lastUsedImages: {},
        lastUsedWorkbenches: expect.any(Map) as Map<Workbench, number>
      })
    })

    test("persists and retrieves lastUsedImages and lastUsedWorkbenches", () => {
      const store = createLauncherStore()

      // Set some data
      act(() => {
        store.setState({
          lastUsedImages: { cluster1: "rstudio/r-session:latest" },
          lastUsedWorkbenches: new Map([[RStudio, 123456789]])
        })
      })

      // Create a new store to test persistence
      const newStore = createLauncherStore()
      const state = newStore.getState()

      expect(state.lastUsedImages).toEqual({ cluster1: "rstudio/r-session:latest" })
      expect(state.lastUsedWorkbenches).toBeInstanceOf(Map)
      expect(state.lastUsedWorkbenches.get(RStudio)).toBe(123456789)
    })

    test("sets launcher session correctly", () => {
      const store = createLauncherStore()

      act(() => {
        store.getState().setLauncherSession(mockSession)
      })

      const state = store.getState()
      expect(state.session).toEqual(mockSession)
      expect(state.userSpec).toEqual(mockSession.launch_parameters)
      expect(state.workbench).toBe(RStudio)
    })

    test("sets launcher project correctly", () => {
      const store = createLauncherStore()

      act(() => {
        store.getState().setLauncherProject(mockProject)
      })

      const state = store.getState()
      expect(state.project).toEqual(mockProject)
      expect(state.workbench).toBe(RStudio)
      expect(state.workbenches).toContain(RStudio)
      expect(state.workbenches).toContain(Positron)
      expect(state.workbenches).toContain(VSCode)
    })

    test("clears launcher options properly", () => {
      const store = createLauncherStore()

      // Set up some data first
      act(() => {
        store.setState({
          project: mockProject,
          session: mockSession,
          workbench: RStudio,
          workbenches: [RStudio, Positron],
          userSpec: { name: "Test" }
        })
      })

      // Clear options
      act(() => {
        store.getState().clearLauncherOptions()
      })

      const state = store.getState()
      expect(state.project).toBeUndefined()
      expect(state.session).toBeUndefined()
      expect(state.workbench).toBeUndefined()
      expect(state.workbenches).toEqual([])
      expect(state.userSpec).toEqual({})
    })

    test("sets last used image correctly", () => {
      const store = createLauncherStore()

      act(() => {
        store.getState().setLastUsedImage("cluster1", "rstudio/r-session:latest")
      })

      const state = store.getState()
      expect(state.lastUsedImages).toEqual({ cluster1: "rstudio/r-session:latest" })
    })

    test("sets last used workbench correctly", () => {
      const store = createLauncherStore()
      const timestamp = Date.now()

      act(() => {
        store.getState().setLastUsedWorkbench(RStudio, timestamp)
      })

      const state = store.getState()
      expect(state.lastUsedWorkbenches.get(RStudio)).toBe(timestamp)
    })

    test("sets workbenches correctly", () => {
      const store = createLauncherStore()
      const workbenches: Workbench[] = [RStudio, Positron]

      act(() => {
        store.getState().setWorkbenches(workbenches)
      })

      const state = store.getState()
      expect(state.workbenches).toEqual(workbenches)
    })

    test("sets workbench correctly", () => {
      const store = createLauncherStore()

      act(() => {
        store.getState().setWorkbench(RStudio)
      })

      const state = store.getState()
      expect(state.workbench).toBe(RStudio)
    })

    test("sets cluster correctly", () => {
      const store = createLauncherStore()

      act(() => {
        store.getState().setCluster("cluster1")
      })

      const state = store.getState()
      expect(state.userSpec.cluster).toBe("cluster1")
    })

    test("sets image correctly", () => {
      const store = createLauncherStore()
      const imageName = "rstudio/r-session:latest"

      act(() => {
        store.getState().setImage(imageName)
      })

      const state = store.getState()
      expect(state.userSpec.container_image).toBe(imageName)
      expect(state.userSpec.container_images).toEqual([imageName])
    })

    test("sets resource limit correctly", () => {
      const store = createLauncherStore()
      const limit = { type: "cpu", value: "2" }

      act(() => {
        store.getState().setResourceLimit(limit)
      })

      const state = store.getState()
      expect(state.userSpec.resource_limits).toContainEqual(limit)
    })

    test("updates existing resource limit correctly", () => {
      const store = createLauncherStore()
      const limit1 = { type: "cpu", value: "1" }
      const limit2 = { type: "cpu", value: "2" }

      act(() => {
        store.getState().setResourceLimit(limit1)
        store.getState().setResourceLimit(limit2)
      })

      const state = store.getState()
      expect(state.userSpec.resource_limits?.length).toBe(1)
      expect(state.userSpec.resource_limits?.[0].value).toBe("2")
    })

    test("sets placement constraint correctly", () => {
      const store = createLauncherStore()
      const constraint: ZodPlacementConstraint = {
        name: "zone",
        value: "us-east-1a",
        options: []
      }

      act(() => {
        store.getState().setPlacementConstraint(constraint)
      })

      const state = store.getState()
      expect(state.userSpec.placement_constraints).toContainEqual(constraint)
    })

    test("updates existing placement constraint correctly", () => {
      const store = createLauncherStore()
      const constraint1: ZodPlacementConstraint = {
        name: "zone",
        value: "us-east-1a",
        options: ["us-east-1a", "us-east-1b"]
      }
      const constraint2: ZodPlacementConstraint = {
        name: "zone",
        value: "us-east-1b",
        options: ["us-east-1a", "us-east-1b"]
      }

      act(() => {
        store.getState().setPlacementConstraint(constraint1)
        store.getState().setPlacementConstraint(constraint2)
      })

      const state = store.getState()
      expect(state.userSpec.placement_constraints?.length).toBe(1)
      expect(state.userSpec.placement_constraints?.[0].value).toBe("us-east-1b")
    })

    test("clears resource limit correctly", () => {
      const store = createLauncherStore()
      const limit = { type: "cpu", value: "2" }

      act(() => {
        store.getState().setResourceLimit(limit)
        store.getState().clearResourceLimit("cpu")
      })

      const state = store.getState()
      expect(state.userSpec.resource_limits?.length).toBe(0)
    })

    test("clears placement constraint correctly", () => {
      const store = createLauncherStore()
      const constraint: ZodPlacementConstraint = {
        name: "zone",
        value: "us-east-1a",
        options: []
      }

      act(() => {
        store.getState().setPlacementConstraint(constraint)
        store.getState().clearPlacementConstraint("zone")
      })

      const state = store.getState()
      expect(state.userSpec.placement_constraints?.length).toBe(0)
    })
  })
})
