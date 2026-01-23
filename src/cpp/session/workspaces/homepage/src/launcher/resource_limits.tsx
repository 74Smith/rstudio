import { idName } from "./utils"
import { ResourceLimitField } from "./resource_limit"
import type { ZodResourceLimit } from "@/lib/api/launcher_schemas"

export function ResourceLimits({ limits, disabled }: { limits: ZodResourceLimit[]; disabled?: boolean }) {
  return !limits.length
    ? null
    : limits
        .filter((limit) => !["CPU Request", "Memory Request"].includes(limit.type))
        .map((limit) => (
          <div key={limit.type} className="resource-limit" id={`rstudio_group_${idName(limit.type)}`}>
            <ResourceLimitField {...limit} disabled={disabled} />
          </div>
        ))
}
