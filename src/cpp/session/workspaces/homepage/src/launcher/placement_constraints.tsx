import { idName } from "./utils"
import { PlacementConstraintField } from "./placement_constraint"
import type { ZodPlacementConstraint, ZodResourceProfile } from "@/lib/api/launcher_schemas"

export function PlacementConstraints({
  profile,
  constraints,
  disabled
}: {
  profile?: ZodResourceProfile
  constraints: ZodPlacementConstraint[]
  disabled?: boolean
}) {
  // the profile can have fewer constraints than the cluster
  // if the profile does not specify a constraint then the user is free to choose any value
  // if the profile specifies a constraint value then it is fixed - user cannot edit
  const profileConstraints = profile?.placementConstraints ?? []

  return !constraints.length
    ? null
    : constraints.map(({ name, value, options }) => (
        <div key={name} className="resource-limit" id={`rstudio_group_${idName(name)}`}>
          <PlacementConstraintField
            name={name}
            options={options}
            disabled={disabled ?? profileConstraints.some((constr) => constr.name === name)}
            value={value}
          />
        </div>
      ))
}
