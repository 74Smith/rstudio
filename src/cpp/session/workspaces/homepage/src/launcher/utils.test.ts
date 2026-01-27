import { describe, test, expect } from "vitest"
import {
  fieldName,
  formatNumber,
  getAvailableClusters,
  getAvailableImages,
  getDefaultImage,
  getDefaultProfile,
  getDefaultQueue,
  getPlacementConstraints,
  getResourceLimits,
  idName,
  isResourceLimitDisabled,
  resourceUnits,
  unFormatNumber,
  validateInput,
  validateResourceProfile
} from "./utils"
import type { ZodGetInfoResult, ZodResourceLimit } from "@/lib/api/launcher_schemas"
import { JupyterLab, JupyterNotebook, Positron, RStudio, VSCode, type Workbench } from "@/lib/workbenches"
import { ShowClusterTypes } from "@/lib/api/launcher_types"

describe("field name formatting", () => {
  test.each([
    ["cpuCount", "CPUs"],
    ["cpuTime", "CPU Time"],
    ["memory", "Memory"],
    ["memorySwap", "Swap"]
  ])("expected field name: %s -> %s", (input, expected) => {
    const name = fieldName(input)
    expect(name).toBe(expected)
  })

  test("unknown field name -> input value", () => {
    const input = "unknown limit"
    const name = fieldName(input)
    expect(name).toBe(input)
  })
})

describe("id name formatting", () => {
  test.each([
    ["cpuCount", "cpus"],
    ["cpuTime", "cpu_time"],
    ["memory", "memory"],
    ["memorySwap", "swap"]
  ])("expected id name: %s -> %s", (input, expected) => {
    const name = idName(input)
    expect(name).toBe(expected)
  })
})

describe("resource units", () => {
  test.each([
    ["cpuCount", "CPUs"],
    ["memory", "GB"],
    ["memorySwap", "GB"]
  ])("known/expected units: %s -> %s", (input, expected) => {
    const units = resourceUnits(input)
    expect(units).toBe(expected)
  })

  test.each(["cpuTime", "unknown limit"])("unknown units return empty string", (input) => {
    const units = resourceUnits(input)
    expect(units).toBe("")
  })
})

describe("format number (MB to GB)", () => {
  test.each([
    ["1024", "1"],
    ["512", "0.5"],
    ["2048", "2"],
    ["2000", "1.95"]
  ])("expected formatted number to GB: %s -> %s", (input, expected) => {
    const formatted = formatNumber(input, "GB")
    expect(formatted).toBe(expected)
  })

  test.each(["not a number", "", undefined])("invalid or empty input -> %s", (input) => {
    const formatted = formatNumber(input, "GB")
    expect(formatted).toBe(input)
  })

  test.each(["1024", "512", "2048", "2000"])('did not pass "GB" as units -> %s', (input) => {
    const formatted = formatNumber(input, "something")
    expect(formatted).toBe(input)
  })
})

describe("unformat number (GB to MB)", () => {
  test.each([
    ["1", "1024"],
    ["0.5", "512"],
    ["2", "2048"],
    ["1.95", "1996.8"]
  ])("expected unformatted number to MB: %s -> %s", (input, expected) => {
    const unformatted = unFormatNumber(input, "GB")
    expect(unformatted).toBe(expected)
  })

  test.each(["not a number", "", undefined])("invalid or empty input -> %s", (input) => {
    const unformatted = unFormatNumber(input, "GB")
    expect(unformatted).toBe(input)
  })

  test.each(["1", "0.5", "2", "1.95"])('did not pass "GB" as units, -> %s', (input) => {
    const unformatted = unFormatNumber(input, "something")
    expect(unformatted).toBe(input)
  })
})

describe("input (resource limit) validation", () => {
  test.each(["cpuCount", "cpuTime", "memory", "memorySwap", "unknown"])(
    "empty or undefined input is valid for type: %s",
    (type) => {
      const result = validateInput(type, "")
      expect(result).toBeUndefined()
    }
  )

  test.each(["cpuCount", "cpuTime", "memory", "memorySwap", "unknown"])(
    "defined but NaN value fails validation: %s",
    (type) => {
      const result = validateInput(type, "not a number")
      expect(result).toBeTypeOf("string")
    }
  )

  test.each(["cpuCount", "cpuTime", "memory", "memorySwap", "unknown"])(
    "negative value (never allowed) validation for type %s",
    (type) => {
      const result = validateInput(type, "-1")
      expect(result).toBeTypeOf("string")
    }
  )

  test.each<[string, "string" | "undefined"]>([
    ["cpuCount", "string"],
    ["cpuTime", "string"],
    ["memory", "string"],
    ["memorySwap", "string"],
    ["unknown", "undefined"]
  ])("zero value validation for type %s -> error is %s", (type, outputType) => {
    const result = validateInput(type, "0")
    expect(result).toBeTypeOf(outputType)
  })

  test.each<{ type: string; value: string; max?: string; units?: string; resultType: "string" | "undefined" }>([
    { type: "cpuCount", value: "5", resultType: "undefined" },
    { type: "cpuCount", value: "5", max: "3", resultType: "undefined" },
    { type: "cpuCount", value: "3", max: "5", resultType: "undefined" },
    { type: "cpuCount", value: "5", max: "3", units: "CPUs", resultType: "string" },
    { type: "cpuCount", value: "3", max: "5", units: "CPUs", resultType: "undefined" },

    { type: "memory", value: "16", resultType: "undefined" },
    { type: "memory", value: "2000", max: "500", resultType: "undefined" },
    { type: "memory", value: "1024", max: "512", resultType: "undefined" },
    { type: "memory", value: "2048", max: "1024", units: "GB", resultType: "string" },
    { type: "memory", value: "1024", max: "2048", units: "GB", resultType: "undefined" },

    { type: "unknown", value: "16", resultType: "undefined" },
    { type: "unknown", value: "2000", max: "500", resultType: "undefined" },
    { type: "unknown", value: "1024", max: "512", resultType: "undefined" },
    { type: "unknown", value: "2048", max: "1024", units: "GB", resultType: "string" },
    { type: "unknown", value: "1024", max: "2048", units: "GB", resultType: "undefined" }
  ])(
    "validation for type $type, value $value $units, max value $max $units -> error is $resultType",
    ({ type, value, max, units, resultType }) => {
      const result = validateInput(type, value, max, units)
      expect(result).toBeTypeOf(resultType)
    }
  )
})

function getInfo(): ZodGetInfoResult {
  return {
    clusters: [
      {
        name: "session cluster",
        type: "Local",
        placementConstraints: null,
        queues: [],
        images: [
          {
            image: "session image",
            workbenches: {
              [JupyterLab]: {
                supports_interactive_sessions: true,
                supports_adhoc_jobs: false
              },
              [JupyterNotebook]: {
                supports_interactive_sessions: true,
                supports_adhoc_jobs: false
              },
              [Positron]: {
                supports_interactive_sessions: true,
                supports_adhoc_jobs: false
              },
              [RStudio]: {
                supports_interactive_sessions: true,
                supports_adhoc_jobs: false
              },
              [VSCode]: {
                supports_interactive_sessions: true,
                supports_adhoc_jobs: false
              }
            }
          },
          {
            image: "mixed image",
            workbenches: {
              [JupyterLab]: {
                supports_interactive_sessions: true,
                supports_adhoc_jobs: false
              },
              [JupyterNotebook]: {
                supports_interactive_sessions: false,
                supports_adhoc_jobs: true
              },
              [Positron]: {
                supports_interactive_sessions: false,
                supports_adhoc_jobs: false
              },
              [RStudio]: {
                supports_interactive_sessions: true,
                supports_adhoc_jobs: false
              },
              [VSCode]: {
                supports_interactive_sessions: true,
                supports_adhoc_jobs: true
              }
            }
          },
          {
            image: "compute",
            workbenches: {
              [JupyterLab]: {
                supports_interactive_sessions: false,
                supports_adhoc_jobs: true
              },
              [JupyterNotebook]: {
                supports_interactive_sessions: false,
                supports_adhoc_jobs: true
              },
              [Positron]: {
                supports_interactive_sessions: false,
                supports_adhoc_jobs: true
              },
              [RStudio]: {
                supports_interactive_sessions: false,
                supports_adhoc_jobs: true
              },
              [VSCode]: {
                supports_interactive_sessions: false,
                supports_adhoc_jobs: true
              }
            }
          }
        ],
        resourceLimits: null,
        supportsContainers: false,
        config: [],
        allowUnknownImages: false,
        resourceProfiles: [],
        workbenches: {
          [JupyterLab]: {
            supports_interactive_sessions: true,
            supports_adhoc_jobs: false
          },
          [JupyterNotebook]: {
            supports_interactive_sessions: true,
            supports_adhoc_jobs: false
          },
          [Positron]: {
            supports_interactive_sessions: true,
            supports_adhoc_jobs: false
          },
          [RStudio]: {
            supports_interactive_sessions: true,
            supports_adhoc_jobs: false
          },
          [VSCode]: {
            supports_interactive_sessions: true,
            supports_adhoc_jobs: false
          }
        }
      },
      {
        name: "mixed cluster",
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
          [JupyterLab]: {
            supports_interactive_sessions: true,
            supports_adhoc_jobs: false
          },
          [JupyterNotebook]: {
            supports_interactive_sessions: false,
            supports_adhoc_jobs: true
          },
          [Positron]: {
            supports_interactive_sessions: true,
            supports_adhoc_jobs: true
          },
          [RStudio]: {
            supports_interactive_sessions: true,
            supports_adhoc_jobs: false
          },
          [VSCode]: {
            supports_interactive_sessions: false,
            supports_adhoc_jobs: false
          }
        }
      },
      {
        name: "compute",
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
          [JupyterLab]: {
            supports_interactive_sessions: false,
            supports_adhoc_jobs: true
          },
          [JupyterNotebook]: {
            supports_interactive_sessions: false,
            supports_adhoc_jobs: true
          },
          [Positron]: {
            supports_interactive_sessions: false,
            supports_adhoc_jobs: true
          },
          [RStudio]: {
            supports_interactive_sessions: false,
            supports_adhoc_jobs: true
          },
          [VSCode]: {
            supports_interactive_sessions: false,
            supports_adhoc_jobs: true
          }
        }
      }
    ],
    result: false,
    version: {
      major: 0,
      minor: 0
    },
    workbenches: {
      [JupyterLab]: {
        default_cluster: "",
        default_image: "",
        allow_insecure_context: true
      },
      [JupyterNotebook]: {
        default_cluster: "",
        default_image: "",
        allow_insecure_context: true
      },
      [Positron]: {
        default_cluster: "",
        default_image: "",
        allow_insecure_context: false
      },
      [RStudio]: {
        default_cluster: "",
        default_image: "",
        allow_insecure_context: true
      },
      [VSCode]: {
        default_cluster: "",
        default_image: "",
        allow_insecure_context: false
      }
    }
  }
}

describe("get available clusters", () => {
  test("get interactive clusters no workbench is empty array", () => {
    expect(getAvailableClusters(getInfo())).toEqual([])
  })

  test.each<{ workbench: Workbench; clusters: string[] }>([
    { workbench: JupyterLab, clusters: ["mixed cluster", "session cluster"] },
    { workbench: JupyterNotebook, clusters: ["session cluster"] },
    { workbench: Positron, clusters: ["mixed cluster", "session cluster"] },
    { workbench: RStudio, clusters: ["mixed cluster", "session cluster"] },
    { workbench: VSCode, clusters: ["session cluster"] }
  ])(
    "get interactive (can launch sessions) clusters for workbench $workbench -> $clusters",
    ({ workbench, clusters }) => {
      const result = getAvailableClusters(getInfo(), workbench).map((c) => c.name)
      expect(result).toEqual(clusters)
    }
  )

  test.each<{ workbench: Workbench; clusters: string[] }>([
    { workbench: JupyterLab, clusters: ["compute"] },
    { workbench: JupyterNotebook, clusters: ["compute", "mixed cluster"] },
    { workbench: Positron, clusters: ["compute", "mixed cluster"] },
    { workbench: RStudio, clusters: ["compute"] },
    { workbench: VSCode, clusters: ["compute"] }
  ])("get non-interactive (jobs only) clusters for workbench $workbench -> $clusters", ({ workbench, clusters }) => {
    const result = getAvailableClusters(getInfo(), workbench, ShowClusterTypes.NonInteractive).map((c) => c.name)
    expect(result).toEqual(clusters)
  })

  test.each<{ workbench: Workbench; clusters: string[] }>([
    { workbench: JupyterLab, clusters: ["compute", "mixed cluster", "session cluster"] },
    { workbench: JupyterNotebook, clusters: ["compute", "mixed cluster", "session cluster"] },
    { workbench: Positron, clusters: ["compute", "mixed cluster", "session cluster"] },
    { workbench: RStudio, clusters: ["compute", "mixed cluster", "session cluster"] },
    { workbench: VSCode, clusters: ["compute", "mixed cluster", "session cluster"] }
  ])("get all clusters for workbench $workbench -> $clusters", ({ workbench, clusters }) => {
    const result = getAvailableClusters(getInfo(), workbench, ShowClusterTypes.All).map((c) => c.name)
    expect(result).toEqual(clusters)
  })
})

describe("get available images", () => {
  test("get images no workbench and no cluster is empty array", () => {
    expect(getAvailableImages()).toEqual([])
  })

  test("get images with workbench and no cluster is empty array", () => {
    expect(getAvailableImages(Positron)).toEqual([])
  })

  test.each<{ workbench: Workbench; images: string[] }>([
    { workbench: JupyterLab, images: ["mixed image", "session image"] },
    { workbench: JupyterNotebook, images: ["session image"] },
    { workbench: Positron, images: ["session image"] },
    { workbench: RStudio, images: ["mixed image", "session image"] },
    { workbench: VSCode, images: ["mixed image", "session image"] }
  ])("get interactive (can launch sessions) images for workbench $workbench -> $images", ({ workbench, images }) => {
    const result = getAvailableImages(workbench, getInfo().clusters[0]).map((c) => c.image)
    expect(result).toEqual(images)
  })

  test.each<{ workbench: Workbench; images: string[] }>([
    { workbench: JupyterLab, images: ["compute"] },
    { workbench: JupyterNotebook, images: ["compute", "mixed image"] },
    { workbench: Positron, images: ["compute"] },
    { workbench: RStudio, images: ["compute"] },
    { workbench: VSCode, images: ["compute", "mixed image"] }
  ])("get non-interactive (jobs only) images for workbench $workbench -> $images", ({ workbench, images }) => {
    const result = getAvailableImages(workbench, getInfo().clusters[0], ShowClusterTypes.NonInteractive).map(
      (c) => c.image
    )
    expect(result).toEqual(images)
  })

  test.each<{ workbench: Workbench; images: string[] }>([
    { workbench: JupyterLab, images: ["compute", "mixed image", "session image"] },
    { workbench: JupyterNotebook, images: ["compute", "mixed image", "session image"] },
    { workbench: Positron, images: ["compute", "mixed image", "session image"] },
    { workbench: RStudio, images: ["compute", "mixed image", "session image"] },
    { workbench: VSCode, images: ["compute", "mixed image", "session image"] }
  ])("get all images for workbench $workbench -> $images", ({ workbench, images }) => {
    const result = getAvailableImages(workbench, getInfo().clusters[0], ShowClusterTypes.All).map((c) => c.image)
    expect(result).toEqual(images)
  })
})

describe("resource limits", () => {
  test("no cluster -> no limits", () => {
    expect(getResourceLimits()).toEqual([])
  })

  test("cluster with no limits -> no limits", () => {
    expect(getResourceLimits({ resourceLimits: null })).toEqual([])
  })

  test("no cluster with profile -> profile with default values", () => {
    expect(
      getResourceLimits(undefined, {
        limits: [
          { type: "cpuCount", maxValue: "8" },
          { type: "memory", maxValue: "16384", value: "8192" }
        ]
      })
    ).toEqual([
      { type: "cpuCount", maxValue: "8", defaultValue: "8", value: "8" },
      { type: "memory", maxValue: "16384", defaultValue: "8192", value: "8192" }
    ])
  })

  test("cluster with limits and no profile -> cluster limits", () => {
    const clusterLimits: ZodResourceLimit[] = [
      { type: "cpuCount", maxValue: "16" },
      { type: "memory", maxValue: "4096", value: "2048" }
    ]

    const result = getResourceLimits({ resourceLimits: clusterLimits })

    expect(result).toEqual([
      { type: "cpuCount", maxValue: "16", defaultValue: "16", value: "16" },
      { type: "memory", maxValue: "4096", defaultValue: "2048", value: "2048" }
    ])
  })

  test("cluster with limits, profile overrides cluster values", () => {
    const clusterLimits: ZodResourceLimit[] = [
      { type: "cpuCount", maxValue: "16" },
      { type: "memory", maxValue: "4096", value: "2048" },
      { type: "unknown", maxValue: "16384" },
      { type: "swap", defaultValue: "512" }
    ]

    const profileLimits: ZodResourceLimit[] = [
      { type: "cpuCount", maxValue: "8" },
      { type: "memory", maxValue: "8192", value: "4096" },
      { type: "unknown", defaultValue: "4096" },
      { type: "swap", maxValue: "4096", defaultValue: "1024" }
    ]

    const result = getResourceLimits(
      { resourceLimits: clusterLimits },
      {
        limits: profileLimits
      }
    )
    expect(result).toEqual([
      { type: "cpuCount", maxValue: "8", defaultValue: "8", value: "8" },
      { type: "memory", maxValue: "4096", defaultValue: "4096", value: "4096" },
      { type: "unknown", maxValue: "16384", defaultValue: "4096", value: "4096" },
      { type: "swap", maxValue: "4096", defaultValue: "1024", value: "1024" }
    ])
  })
})

describe("placement constraints", () => {
  test("no cluster -> no placement constraints", () => {
    expect(getPlacementConstraints()).toEqual([])
  })

  test("cluster with no placement constraints -> no placement constraints", () => {
    expect(getPlacementConstraints({ placementConstraints: null })).toEqual([])
  })

  test("no cluster with profile -> profile placement constraints", () => {
    expect(
      getPlacementConstraints(undefined, {
        name: "",
        limits: [],
        placementConstraints: [
          {
            name: "options",
            options: [],
            value: "option1"
          },
          {
            name: "open",
            options: []
          }
        ],
        validationErrors: []
      })
    ).toEqual([
      {
        name: "options",
        options: ["option1"],
        value: "option1"
      },
      {
        name: "open",
        options: []
      }
    ])
  })

  test("cluster with placement constraints and no profile -> cluster placement constraints", () => {
    expect(
      getPlacementConstraints({
        placementConstraints: [
          {
            name: "options",
            options: ["option2"],
            value: "option2"
          },
          {
            name: "open",
            options: []
          }
        ]
      })
    ).toEqual([
      {
        name: "options",
        options: ["option2"],
        value: "option2"
      },
      {
        name: "open",
        options: []
      }
    ])
  })

  test("cluster with placement constraints, profile overrides and combines cluster values", () => {
    expect(
      getPlacementConstraints(
        {
          placementConstraints: [
            {
              name: "options",
              options: [],
              value: "option2"
            },
            {
              name: "cluster only",
              options: []
            }
          ]
        },
        {
          name: "",
          limits: [],
          placementConstraints: [
            {
              name: "options",
              options: [],
              value: "option1"
            },
            {
              name: "profile only",
              options: [],
              value: "yes"
            }
          ],
          validationErrors: []
        }
      )
    ).toEqual([
      {
        name: "options",
        options: ["option1", "option2"],
        value: "option1"
      },
      {
        name: "profile only",
        options: ["yes"],
        value: "yes"
      },
      {
        name: "cluster only",
        options: []
      }
    ])
  })
})

describe("default image", () => {
  test("no workbench or cluster -> undefined", () => {
    expect(getDefaultImage(getInfo())).toBeUndefined()
  })

  test("workbench with no cluster -> undefined (cluster must support containers)", () => {
    expect(getDefaultImage(getInfo(), JupyterLab)).toBeUndefined()
  })

  test("workbench with cluster that does not support containers -> undefined", () => {
    const cluster: Parameters<typeof getDefaultImage>[2] = {
      supportsContainers: false,
      defaultImage: "cluster default image",
      images: [],
      workbenches: {
        JupyterLab: undefined,
        "Jupyter Notebook": undefined,
        Positron: undefined,
        RStudio: undefined,
        "VS Code": undefined
      }
    }
    expect(getDefaultImage(getInfo(), JupyterLab, cluster)).toBeUndefined()
  })

  test("workbench with cluster that supports containers -> uses workbench default image", () => {
    const cluster: Parameters<typeof getDefaultImage>[2] = {
      supportsContainers: true,
      defaultImage: "cluster default image",
      images: [],
      workbenches: {
        JupyterLab: undefined,
        "Jupyter Notebook": undefined,
        Positron: undefined,
        RStudio: undefined,
        "VS Code": undefined
      }
    }
    const info = getInfo()
    const jupyterLabInfo = info.workbenches[JupyterLab]
    if (jupyterLabInfo) {
      jupyterLabInfo.default_image = "workbench default image"
    }
    expect(getDefaultImage(info, JupyterLab, cluster)).toBe("workbench default image")
  })

  test("workbench with cluster that supports containers, no workbench default image -> uses cluster default image", () => {
    const cluster: Parameters<typeof getDefaultImage>[2] = {
      supportsContainers: true,
      defaultImage: "cluster default image",
      images: [],
      workbenches: {
        JupyterLab: undefined,
        "Jupyter Notebook": undefined,
        Positron: undefined,
        RStudio: undefined,
        "VS Code": undefined
      }
    }
    expect(getDefaultImage(getInfo(), JupyterLab, cluster)).toBe("cluster default image")
  })

  test("workbench with no default image, cluster that supports containers with no cluster default image -> uses first available image", () => {
    const interactive = {
      supports_interactive_sessions: true,
      supports_adhoc_jobs: false
    }
    const nonInteractive = {
      supports_interactive_sessions: false,
      supports_adhoc_jobs: true
    }
    const cluster: Parameters<typeof getDefaultImage>[2] = {
      supportsContainers: true,
      defaultImage: undefined,
      images: [
        {
          image: "job image",
          workbenches: {
            [JupyterLab]: nonInteractive,
            [JupyterNotebook]: nonInteractive,
            [Positron]: nonInteractive,
            [RStudio]: nonInteractive,
            [VSCode]: nonInteractive
          }
        },
        {
          image: "session image",
          workbenches: {
            [JupyterLab]: interactive,
            [JupyterNotebook]: interactive,
            [Positron]: interactive,
            [RStudio]: interactive,
            [VSCode]: interactive
          }
        }
      ],
      workbenches: {
        JupyterLab: undefined,
        "Jupyter Notebook": undefined,
        Positron: undefined,
        RStudio: undefined,
        "VS Code": undefined
      }
    }
    expect(getDefaultImage(getInfo(), JupyterLab, cluster)).toBe("session image")
  })

  test("workbench with no default image, cluster that supports containers with no default image and no available images -> undefined", () => {
    const cluster: Parameters<typeof getDefaultImage>[2] = {
      supportsContainers: true,
      defaultImage: undefined,
      images: [],
      workbenches: {
        JupyterLab: undefined,
        "Jupyter Notebook": undefined,
        Positron: undefined,
        RStudio: undefined,
        "VS Code": undefined
      }
    }
    expect(getDefaultImage(getInfo(), JupyterLab, cluster)).toBeUndefined()
  })
})

describe("default queue", () => {
  test("no cluster -> undefined", () => {
    expect(getDefaultQueue()).toBeUndefined()
  })

  test("cluster with no explicit default, no queues -> undefined", () => {
    expect(
      getDefaultQueue({
        defaultQueue: undefined,
        queues: []
      })
    ).toBeUndefined()
  })

  test("cluster with explicit default queue, no list of queues -> undefined", () => {
    expect(
      getDefaultQueue({
        defaultQueue: "high_priority",
        queues: []
      })
    ).toBeUndefined()
  })

  test("cluster with explicit default queue, queue not in list of queues -> first available", () => {
    expect(
      getDefaultQueue({
        defaultQueue: "high_priority",
        queues: ["normal", "low_priority"]
      })
    ).toBe("normal")
  })

  test("cluster with explicit default queue, queue in list of queues -> queue", () => {
    expect(
      getDefaultQueue({
        defaultQueue: "high_priority",
        queues: ["high_priority", "normal", "low_priority"]
      })
    ).toBe("high_priority")
  })

  test("cluster with no explicit default, queues available -> first queue", () => {
    expect(
      getDefaultQueue({
        defaultQueue: undefined,
        queues: ["high_priority", "normal", "low_priority"]
      })
    ).toBe("high_priority")
  })
})

describe("default profile", () => {
  test("no cluster -> undefined", () => {
    expect(getDefaultProfile()).toBeUndefined()
  })

  test("cluster with no profiles -> undefined", () => {
    expect(
      getDefaultProfile({
        resourceProfiles: []
      })
    ).toBeUndefined()
  })

  test("cluster with profiles -> first profile", () => {
    expect(
      getDefaultProfile({
        resourceProfiles: [
          {
            name: "high_memory",
            limits: [],
            placementConstraints: [],
            validationErrors: []
          },
          {
            name: "standard",
            limits: [],
            placementConstraints: [],
            validationErrors: []
          }
        ]
      })
    ).toMatchObject({ name: "high_memory" })
  })

  test("cluster with invalid profiles -> first valid profile", () => {
    expect(
      getDefaultProfile({
        resourceProfiles: [
          {
            name: "high_memory",
            limits: [],
            placementConstraints: [],
            validationErrors: ["error"]
          },
          {
            name: "other",
            limits: [],
            placementConstraints: [],
            validationErrors: ["error 2"]
          },
          {
            name: "standard",
            limits: [],
            placementConstraints: [],
            validationErrors: []
          }
        ]
      })
    ).toMatchObject({ name: "standard" })
  })
})

describe("validate resource profiles", () => {
  test("no cluster -> no errors", () => {
    expect(validateResourceProfile()).toEqual([])
  })

  test("cluster, no profile -> no errors", () => {
    const cluster: Parameters<typeof validateResourceProfile>[0] = {
      resourceLimits: null,
      queues: []
    }
    expect(validateResourceProfile(cluster)).toEqual([])
  })

  const cluster: Parameters<typeof validateResourceProfile>[0] = {
    resourceLimits: [
      { type: "cpuCount", maxValue: "16" },
      { type: "memory", maxValue: "4096" }
    ],
    queues: ["default"]
  }

  const unlimitedCluster: Parameters<typeof validateResourceProfile>[0] = {
    resourceLimits: [
      { type: "cpuCount", maxValue: "0" },
      { type: "memory", maxValue: "0" }
    ],
    queues: ["default"]
  }

  const disabledLimits: Parameters<typeof validateResourceProfile>[0] = {
    resourceLimits: [
      { type: "cpuCount", maxValue: "-1" },
      { type: "memory", maxValue: "-1" }
    ],
    queues: ["default"]
  }

  test.each<{
    name: string
    cluster: Parameters<typeof validateResourceProfile>[0]
    profile: Parameters<typeof validateResourceProfile>[1]
  }>([
    {
      name: "no profile overrides",
      cluster,
      profile: {
        limits: []
      }
    },
    {
      name: "profile within cluster limits",
      cluster,
      profile: {
        limits: [
          { type: "cpuCount", value: "10" },
          { type: "memory", value: "2048" }
        ]
      }
    },
    {
      name: "unknown limit type validation skipped",
      cluster,
      profile: {
        limits: [{ type: "unknown", value: "100" }]
      }
    },
    {
      name: "limit with no value, validation skipped",
      cluster,
      profile: {
        limits: [{ type: "cpuCount" }]
      }
    },
    {
      name: "minimum maxValue picked from profile + cluster",
      cluster,
      profile: {
        limits: [{ type: "cpuCount", maxValue: "32", value: "8" }]
      }
    },
    {
      name: "cluster has no limits",
      cluster: {
        resourceLimits: null,
        queues: ["default"]
      },
      profile: {
        limits: [
          { type: "cpuCount", value: "64" },
          { type: "memory", value: "8192" }
        ]
      }
    },
    {
      name: "profile values are at the maxValue",
      cluster,
      profile: {
        limits: [
          { type: "cpuCount", value: "16" },
          { type: "memory", value: "4096" }
        ]
      }
    },
    {
      name: "negative value less than cluster max is allowed if cluster max is negative(disabled)",
      cluster: {
        resourceLimits: null,
        queues: ["default"]
      },
      profile: {
        limits: [
          { type: "cpuCount", maxValue: "-32", value: "-33" },
          { type: "memory", maxValue: "-1", value: "-1" }
        ]
      }
    },
    {
      name: "queue is in cluster queues",
      cluster,
      profile: {
        limits: [],
        queue: "default"
      }
    },
    {
      name: "no profile overrides (custom), unlimited, disabled limits cluster",
      cluster: disabledLimits,
      profile: {
        limits: []
      }
    }
  ])("$name -> valid", ({ cluster, profile }) => {
    expect(validateResourceProfile(cluster, profile)).toEqual([])
  })

  test.each<{
    name: string
    cluster: Parameters<typeof validateResourceProfile>[0]
    profile: Parameters<typeof validateResourceProfile>[1]
    errorCount?: number
  }>([
    {
      name: "invalid (somehow) negative value in profile limit",
      cluster,
      profile: {
        limits: [
          { type: "cpuCount", value: "-10" } // launcher wouldn't allow this, but test anyway
        ]
      }
    },
    {
      name: "invalid (somehow) zero value in profile limit",
      cluster,
      profile: {
        limits: [
          { type: "memory", value: "0" } // launcher wouldn't allow this, but test anyway
        ]
      }
    },
    {
      name: "unknown limits count as invalid if negative",
      cluster,
      profile: {
        limits: [{ type: "unknown", value: "-100" }]
      }
    },
    {
      name: "single maxValue exceeded in merged profile + cluster maximum",
      cluster,
      profile: {
        limits: [
          { type: "cpuCount", maxValue: "32", value: "33" },
          { type: "memory", maxValue: "2048", value: "2048" } // valid, but make sure error count is 1
        ]
      },
      errorCount: 1
    },
    {
      name: "multiple maxValue exceeded in merged profile + cluster maximum",
      cluster: {
        resourceLimits: null,
        queues: ["default"]
      },
      profile: {
        limits: [
          { type: "cpuCount", maxValue: "32", value: "33" },
          { type: "memory", maxValue: "2048", value: "4097" }
        ]
      },
      errorCount: 2
    },
    {
      name: "maxValue is negative (disabled), value is greater",
      cluster: {
        resourceLimits: null,
        queues: ["default"]
      },
      profile: {
        limits: [
          { type: "cpuCount", maxValue: "-32", value: "33" },
          { type: "memory", maxValue: "-1", value: "0" }
        ]
      },
      errorCount: 2
    },
    {
      name: "value of 0 is not allowed if cluster max limit is 0 (unlimited)",
      cluster: {
        resourceLimits: null,
        queues: ["default"]
      },
      profile: {
        limits: [
          { type: "cpuCount", maxValue: "0", value: "0" },
          { type: "memory", maxValue: "0", value: "0" }
        ]
      }
    },
    {
      name: "no profile overrides (custom), unlimited cluster, non-zero values are still required",
      cluster: unlimitedCluster,
      profile: {
        limits: []
      }
    },
    {
      name: "queue not in cluster queues",
      cluster,
      profile: {
        limits: [],
        queue: "nonexistent_queue"
      }
    }
  ])("$name -> invalid", ({ cluster, profile, errorCount }) => {
    if (errorCount !== undefined) {
      expect(validateResourceProfile(cluster, profile).length).toBe(errorCount)
      return
    }
    expect(validateResourceProfile(cluster, profile).length).toBeGreaterThan(0)
  })
})

describe("is resource limit disabled", () => {
  test.each<{
    limit: ZodResourceLimit | undefined
    expected: boolean
  }>([
    { limit: undefined, expected: false },
    { limit: { type: "cpuCount" }, expected: false },
    { limit: { type: "cpuCount", maxValue: "16" }, expected: false },
    { limit: { type: "cpuCount", maxValue: "0" }, expected: false },
    { limit: { type: "cpuCount", maxValue: "-1" }, expected: true },
    { limit: { type: "cpuCount", maxValue: "-32" }, expected: true }
  ])("limit %o -> disabled is %s", ({ limit, expected }) => {
    expect(isResourceLimitDisabled(limit)).toBe(expected)
  })
})
