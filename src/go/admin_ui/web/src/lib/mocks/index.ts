import { Config, Section, SectionSchema } from "../api"

export const MOCK_SCHEMA: SectionSchema = {
  name: "Workbench Configuration",
  key: "workbench",
  sections: [
    {
      name: "New section",
      key: "newSection",
      fields: [
        {
          name: "allow-custom-resources3-no-value",
          type: "boolean",
          default: false,
          constraints: { required: true },
          description: "Whether jobs can use the custom resource profile."
        },
        {
          name: "foo",
          secure: true,
          type: "string",
          default: "Hello, world!",
          description: "No idea",
          constraints: { required: true }
        },
        {
          name: "bar",
          type: "int",
          default: 42,
          description: "no ideas",
          constraints: {
            required: true
          }
        },
        {
          name: "bar (float)",
          type: "float",
          default: 42.1,
          description: "no ideas",
          constraints: {
            required: true
          }
        },
        {
          name: "baz",
          type: "string-list",
          default: [],
          description: "No idea",
          constraints: {
            required: true
          }
        }
      ]
    },
    {
      name: "Distributed Workloads",
      key: "distributedWorkloads",
      fields: [
        {
          name: "allow-custom-resources",
          type: "boolean",
          default: false,
          description: "Whether jobs can use the custom resource profile."
        },
        {
          name: "allow-custom-resources2",
          type: "boolean",
          default: false,
          description: "Whether jobs can use the custom resource profile."
        }
      ],
      sections: [
        {
          name: "Local",
          key: "local",
          fields: [
            {
              name: "allow-custom-resources9",
              type: "boolean",
              default: false,
              description: "Whether jobs can use the custom resource profile."
            }
          ],
          sections: [
            {
              name: "Resource Limits",
              key: "resourceLimits",
              sections: [
                {
                  name: "Resource Limit",
                  key: "",
                  multiValued: true,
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
                      description: "Available resource profiles",
                      default: ["foo", "bar"]
                    }
                  ]
                }
              ]
            },
            {
              name: "Resource Profiles",
              key: "resourceProfiles",
              sections: [
                {
                  name: "Resource Profile",
                  key: "",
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
  ]
}

export const MOCK_VALUES: Config = {
  key: "workbench",
  sections: [
    {
      key: "newSection",
      fields: [
        { key: "allow-custom-resources3-no-value", value: false, version: "1" },
        { key: "foo", value: "Goodbye, world!", version: "1234" },
        { key: "bar", value: 42, version: "1234" },
        { key: "baz", value: ["1", "2"], version: "1234" }
      ]
    },
    {
      key: "distributedWorkloads",
      fields: [{ key: "allow-custom-resources", version: "versionfoo", value: true }],
      sections: [
        {
          key: "local",
          sections: [
            {
              key: "resourceLimits",
              sections: [
                {
                  key: "*",
                  fields: [
                    {
                      key: "allow-custom-resources",
                      version: "ba7ef3f4a1aa697bda2100200f8f6d0f1926c71f54035974774c53f66290409c", // pragma: allowlist secret
                      value: false
                    },
                    {
                      key: "default-cpus",
                      version: "6acc1ac3745cd78e8aa4abbabce31354577242c6bb37b4280f29a46af56a98a7", // pragma: allowlist secret
                      value: 0.0
                    },
                    {
                      key: "default-mem-mb",
                      version: "0e74b1bc00609b9cd7ca37861a4971301fe469217ed215cd32d9809feccdd256", // pragma: allowlist secret
                      value: 0.0
                    },
                    {
                      key: "max-cpus",
                      version: "1671814ed3e95d6cd222a1d88b19023adca615a2ef67e6cf14d3958dc66e594d", // pragma: allowlist secret
                      value: 0.0
                    },
                    {
                      key: "max-mem-mb",
                      version: "17c5b9f3684dd5776102d9af29c4ad7d32e3b987e2358014328b12c7d39b1778", // pragma: allowlist secret
                      value: 0.0
                    }
                  ]
                },
                {
                  key: "@posit-power-users",
                  fields: [
                    {
                      key: "allow-custom-resources",
                      version: "ba7ef3f4a1aa697bda2100200f8f6d0f1926c71f54035974774c53f66290409c", // pragma: allowlist secret
                      value: true
                    },
                    {
                      key: "default-cpus",
                      version: "6acc1ac3745cd78e8aa4abbabce31354577242c6bb37b4280f29a46af56a98a7", // pragma: allowlist secret
                      value: 1.0
                    },
                    {
                      key: "default-mem-mb",
                      version: "0e74b1bc00609b9cd7ca37861a4971301fe469217ed215cd32d9809feccdd256", // pragma: allowlist secret
                      value: 1024.0
                    },
                    {
                      key: "max-cpus",
                      version: "1671814ed3e95d6cd222a1d88b19023adca615a2ef67e6cf14d3958dc66e594d", // pragma: allowlist secret
                      value: 2.0
                    },
                    {
                      key: "max-mem-mb",
                      version: "17c5b9f3684dd5776102d9af29c4ad7d32e3b987e2358014328b12c7d39b1778", // pragma: allowlist secret
                      value: 2048.0
                    },
                    {
                      key: "resource-profiles",
                      version: "342e9fa3092a471368cfeb4354ad339a906df5aecb6325dc1cf4d21f71bc9759", // pragma: allowlist secret
                      value: ["medium", "large"]
                    }
                  ]
                }
              ]
            },
            {
              key: "resourceProfiles",
              sections: [
                {
                  key: "medium",
                  fields: [
                    {
                      key: "name",
                      version: "19579449a0dadb88961e8bdd2f43385e541e043013b9217fd008210d4bba97ca", // pragma: allowlist secret
                      value: "Medium"
                    },
                    {
                      key: "cpus",
                      version: "6acc1ac3745cd78e8aa4abbabce31354577242c6bb37b4280f29a46af56a98a7", // pragma: allowlist secret
                      value: 2.0
                    },
                    {
                      key: "mem-mb",
                      version: "0e74b1bc00609b9cd7ca37861a4971301fe469217ed215cd32d9809feccdd256", // pragma: allowlist secret
                      value: 2048.0
                    }
                  ]
                },
                {
                  key: "large",
                  fields: [
                    {
                      key: "name",
                      version: "19579449a0dadb88961e8bdd2f43385e541e043013b9217fd008210d4bba97ca", // pragma: allowlist secret
                      value: "Large"
                    },
                    {
                      key: "cpus",
                      version: "6acc1ac3745cd78e8aa4abbabce31354577242c6bb37b4280f29a46af56a98a7", // pragma: allowlist secret
                      value: 4.0
                    },
                    {
                      key: "mem-mb",
                      version: "0e74b1bc00609b9cd7ca37861a4971301fe469217ed215cd32d9809feccdd256", // pragma: allowlist secret
                      value: 4096.0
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

export const MOCK_RESOURCE_LIMIT = {
  "allow-custom-resources": {
    version: "ba7ef3f4a1aa697bda2100200f8f6d0f1926c71f54035974774c53f66290409c", // pragma: allowlist secret
    value: false
  },
  "default-cpus": {
    version: "6acc1ac3745cd78e8aa4abbabce31354577242c6bb37b4280f29a46af56a98a7", // pragma: allowlist secret
    value: 0.0
  },
  "default-mem-mb": {
    version: "0e74b1bc00609b9cd7ca37861a4971301fe469217ed215cd32d9809feccdd256", // pragma: allowlist secret
    value: 0.0
  },
  "max-cpus": {
    version: "1671814ed3e95d6cd222a1d88b19023adca615a2ef67e6cf14d3958dc66e594d", // pragma: allowlist secret
    value: 0.0
  },
  "max-mem-mb": {
    version: "17c5b9f3684dd5776102d9af29c4ad7d32e3b987e2358014328b12c7d39b1778", // pragma: allowlist secret
    value: 0.0
  }
}

export const MOCK_ERRORS: Section = {
  key: "workbench",
  sections: [
    {
      key: "distributedWorkloads",
      sections: [
        {
          key: "local",
          sections: [
            {
              key: "resourceLimits",
              sections: [
                {
                  key: "@posit-power-users",
                  fields: [
                    {
                      key: "allow-custom-resources",
                      version: "ba7ef3f4a1aa697bda2100200f8f6d0f1926c71f54035974774c53f66290409c", // pragma: allowlist secret
                      value: "yes",
                      errors: [{ type: "invalid_type", level: "error", message: "Invalid value. Must be a boolean." }]
                    },
                    {
                      key: "max-cpus",
                      version: "6acc1ac3745cd78e8aa4abbabce31354577242c6bb37b4280f29a46af56a98a7", // pragma: allowlist secret
                      value: 10.0,
                      errors: [
                        { type: "constraint", level: "error", message: "Value must be less than or equal to 8.0." }
                      ]
                    },
                    {
                      key: "resource-profiles",
                      version: "342e9fa3092a471368cfeb4354ad339a906df5aecb6325dc1cf4d21f71bc9759", // pragma: allowlist secret
                      value: ["medium", "large", "xlarge"],
                      errors: [
                        {
                          type: "constraint",
                          level: "error",
                          message: "Invalid value. 'xlarge' is not a valid resource profile."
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
  ]
}
