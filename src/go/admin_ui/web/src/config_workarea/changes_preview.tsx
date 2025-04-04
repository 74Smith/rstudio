import { Card, CardContent, CardDescription, CardHeader, CardTitle } from "@/components/ui/card"
import { Errors } from "@/components/ui/errors"
import { Updating } from "@/icons/updating"
import { FieldSchemaType, FieldSchemaValue } from "@/lib/api"
import { useDataStore } from "@/lib/store"
import { fieldValueToString, findTitle, isDraftField, isDraftSection } from "@/lib/utils"
import { useMemo } from "react"
import { validateChanges } from "./config_client"

/**
 * Hook to show the validation results.
 *
 * The validation results are updated after a save or validate API call.
 */
const useValidationResults = () => {
  const { config } = useDataStore()
  return useMemo(() => {
    return validateChanges(config)
  }, [config])
}

export function ChangesPreview() {
  const format = (type?: FieldSchemaType, value?: FieldSchemaValue) => {
    return fieldValueToString(type ?? "string", value ?? null)
  }

  const results = useValidationResults()

  const changes = [...results.diffs]
  const extraErrorNodes = [...results.errors.values()]
  const count = changes.reduce((acc, [, diffs]) => acc + diffs.filter((diff) => !diff.exclude).length, 0)

  return (
    <div>
      {extraErrorNodes.length > 0 && (
        <Card className="my-1">
          <CardHeader>
            <CardTitle>Alerts</CardTitle>
            <CardDescription>Additional errors, warnings, and information from validation</CardDescription>
          </CardHeader>
          <CardContent>
            {extraErrorNodes.map((node) => (
              <div key={node.cid}>
                <p className="font-bold"> {findTitle(node)}</p>
                <Errors errors={node.errors} />
              </div>
            ))}
          </CardContent>
        </Card>
      )}
      <h2 className="mt-6 px-4 text-2xl font-medium">Pending Changes ({count})</h2>
      <div className="ml-4 p-2">
        {changes.map(([key, diffs]) => (
          <div key={key} className="mb-2">
            <h2 className="font-bold">{key}</h2>
            <ul className="grid grid-cols-[repeat(4,max-content)]">
              {diffs.map((diff) =>
                isDraftField(diff.target) ? (
                  <li key={diff.target.cid} className="col-span-full ml-2 grid grid-cols-subgrid items-center gap-x-1">
                    <div className="relative mr-6">
                      <div className="absolute top-1/2 size-[.4rem] -translate-y-1/2 rounded rounded-full bg-current" />
                      <div className="ml-4">{diff.target.key}:</div>
                    </div>
                    {isDraftField(diff.target.source) ? (
                      <div className="justify-self-end">{format(diff.type, diff.target.source.value)}</div>
                    ) : (
                      <div />
                    )}
                    <Updating className="justify-self-center" />
                    <div>{format(diff.type, diff.target.value)}</div>
                    {!!diff.target.errors?.length && (
                      <Errors className="col-span-full -my-1 pl-4" errors={diff.target.errors} />
                    )}
                  </li>
                ) : isDraftSection(diff.target) ? (
                  <li key={diff.target.cid} className="col-span-full">
                    {diff.description}
                    {!!diff.target.errors?.length && (
                      <Errors className="col-span-full -my-1 pl-4" errors={diff.target.errors} />
                    )}
                  </li>
                ) : null
              )}
            </ul>
          </div>
        ))}
      </div>
    </div>
  )
}
