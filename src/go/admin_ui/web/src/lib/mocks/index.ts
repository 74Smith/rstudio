import { ConfigSchema } from "../api"

export const MOCK_SCHEMA: ConfigSchema = {
  name: "Workbench Configuration",
  key: "workbench",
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
              multiValued: true,
              autoCompleteType: "uri",
              autoCompleteValue: "/completions/workbench/distributedWorkloads/resourceLimits",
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
                  autoCompleteType: "key",
                  autoCompleteValue: "workbench.distributedWorkloads.local.resourceProfiles",
                  description: "Available resource profiles",
                  default: ["foo"]
                }
              ]
            },
            {
              name: "Resource Profiles",
              key: "resourceProfiles",
              multiValued: true,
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
