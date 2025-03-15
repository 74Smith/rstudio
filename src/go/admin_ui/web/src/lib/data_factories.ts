import type { Config, Section, SectionSchema } from "./api"

export function createSchema(): SectionSchema {
  return {
    name: "Workbench Configuration",
    key: "root",
    sections: [
      {
        name: "Distributed Workloads",
        key: "distributedWorkloads",
        sections: [
          {
            name: "Local",
            key: "local",
            sections: [
              {
                name: "Resource Limits",
                key: "resourceLimits",
                source: [
                  {
                    type: "ini",
                    value: "launcher.local.profiles.conf"
                  }
                ],
                sections: [
                  {
                    name: "Limit Profile",
                    key: "",
                    source: [
                      {
                        type: "ini",
                        value: "launcher.local.profiles.conf"
                      }
                    ],
                    multiValued: true,
                    autoComplete: {
                      type: "uri",
                      value: "/completions/workbench/distributedWorkloads/resourceLimits"
                    },
                    fields: [
                      {
                        name: "allow-custom-resources",
                        type: "boolean",
                        default: false,
                        description: "Whether jobs can use the custom resource profile."
                      },
                      {
                        name: "default-cpus",
                        type: "float",
                        default: 0.0,
                        description:
                          "Number of CPUs available to a job by default if not specified by the job. 0.0 means no limit."
                      },
                      {
                        name: "default-mem-mb",
                        type: "float",
                        default: 0.0,
                        description:
                          "Number of MB of RAM available to a job by default if not specified by the job. 0.0 means no limit."
                      },
                      {
                        name: "max-cpus",
                        type: "float",
                        default: 0.0,
                        description:
                          "Maximum number of CPUs available to a job. Setting this to a negative value will disable setting CPUs on a job. If set, the value of default-cpus will always be used. 0.0 means no limit."
                      },
                      {
                        name: "max-mem-mb",
                        type: "float",
                        default: 0.0,
                        description:
                          "Maximum number of MB of RAM available to a job. Setting this to a negative value will disable setting memory on a job. If set, the value of default-mem-mb will always be used. 0.0 means no limit."
                      },
                      {
                        name: "resource-profiles",
                        type: "string-list",
                        autoComplete: {
                          type: "key",
                          value: "workbench.distributedWorkloads.local.resourceProfiles"
                        },
                        description: "Available resource profiles",
                        default: []
                      }
                    ]
                  }
                ]
              },
              {
                name: "Resource Profiles",
                key: "resourceProfiles",
                source: [
                  {
                    type: "ini",
                    value: "launcher.local.resources.conf"
                  }
                ],
                sections: [
                  {
                    name: "Resource Profile",
                    key: "",
                    multiValued: true,
                    source: [
                      {
                        type: "ini",
                        value: "launcher.local.resources.conf"
                      }
                    ],
                    fields: [
                      {
                        name: "name",
                        type: "string",
                        description:
                          "A user-friendly name for the profile, e.g. Default (1 CPU, 4G mem) or m4.xlarge. Defaults to the profile title.",
                        default: ""
                      },
                      {
                        name: "cpus",
                        type: "float",
                        description: "The CPU limit.",
                        default: 0.0
                      },
                      {
                        name: "mem-mb",
                        type: "float",
                        description: "The memory limit, in megabytes.",
                        default: 0.0
                      }
                    ]
                  }
                ]
              }
            ]
          }
        ]
      }
    ]
  }
}

export function createValues(schema: SectionSchema): Config {
  let section: Section = {}
  for (const field of schema.fields ?? []) {
    section[field.name] = {
      version: Math.random().toString(16).slice(2),
      value: field.default
    }
  }
  if (schema.sections) {
    for (const subSection of schema.sections) {
      section = { ...section, ...createValues(subSection) }
    }
  }

  if (schema.multiValued) {
    return { [Math.random().toString(16).slice(2)]: section }
  }
  return { [schema.key]: section }
}
