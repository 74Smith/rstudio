import { useClient } from "@/client_provider"
import { FieldSchemaType, FieldSchemaValue } from "@/lib/api"
import { fieldValueToString, isDraftField, isDraftSection } from "@/lib/utils"

export function ChangesPreview() {
  const client = useClient().configClient

  const format = (type?: FieldSchemaType, value?: FieldSchemaValue) => {
    return fieldValueToString(type ?? "string", value ?? null)
  }

  const changes = [...client.getChanges()]
  const count = changes.reduce((acc, [, diffs]) => acc + diffs.length, 0)

  return (
    <div>
      <h2 className="mt-6 px-4 text-2xl font-medium">Pending Changes ({count})</h2>
      <div className="ml-4 p-2">
        {changes.map(([key, diffs]) => (
          <div className="mb-2">
            <h2 className="font-bold">{key}</h2>
            <ul className="grid grid-cols-[repeat(4,max-content)]">
              {diffs.map((diff, index) =>
                isDraftField(diff.target) ? (
                  <li className="col-span-full ml-2 grid grid-cols-subgrid items-center gap-1" key={index}>
                    <div className="relative mr-6">
                      <div className="absolute top-1/2 size-[.4rem] -translate-y-1/2 rounded rounded-full bg-current" />
                      <div className="ml-4">{diff.target.key}:</div>
                    </div>
                    {isDraftField(diff.target.source) ? (
                      <div className="justify-self-end">{format(diff.type, diff.target.source.value)}</div>
                    ) : (
                      <div />
                    )}
                    --&gt;
                    <div>{format(diff.type, diff.target.value)}</div>
                  </li>
                ) : isDraftSection(diff.target) ? (
                  <li className="col-span-full">{diff.description}</li>
                ) : null
              )}
            </ul>
          </div>
        ))}
      </div>
    </div>
  )
}
