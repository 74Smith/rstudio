import { useClient } from "@/client_provider"
import { Adding } from "@/icons/adding"
import { Removing } from "@/icons/removing"
import { Updating } from "@/icons/updating"
import { FieldSchemaType, FieldSchemaValue } from "@/lib/api"
import { DiffAction, fieldValueToString, isDraftField, isDraftSection } from "@/lib/utils"
import { Fragment } from "react/jsx-runtime"

export function ChangesPreview() {
  const client = useClient().configClient

  const icon = (action: DiffAction["action"]) => {
    switch (action) {
      case "add":
        return <Adding className="justify-self-center text-blue-600" />
      case "remove":
        return <Removing className="justify-self-center text-red-600" />
      case "update":
      case "rename":
        return <Updating className="justify-self-center text-green-600" />
      default:
        return <pre className="justify-self-center">{action}</pre>
    }
  }

  const format = (type?: FieldSchemaType, value?: FieldSchemaValue) => {
    return fieldValueToString(type ?? "string", value)
  }

  return (
    <div>
      <h1 className="text-xl">Pending Changes</h1>
      <div className="grid grid-cols-[repeat(4,max-content)] items-center gap-1 p-2">
        {[...client.getChanges()].map(([key, diffs]) => (
          <Fragment key={key}>
            <h2 className="col-span-full font-bold">
              {key.split(".").map((val, index) => (
                <Fragment key={index}>
                  {index > 0 && <span className="inline-block w-3 text-center">:</span>}
                  <span>{val}</span>
                </Fragment>
              ))}
            </h2>
            {diffs.map((diff, index) =>
              isDraftField(diff.target) ? (
                <Fragment key={index}>
                  <pre className="ml-4">{diff.target.key}</pre>
                  {isDraftField(diff.target.source) ? (
                    <pre className="justify-self-end">{format(diff.type, diff.target.source.value)}</pre>
                  ) : (
                    <div />
                  )}
                  {icon(diff.action)}
                  <pre>{format(diff.type, diff.target.value)}</pre>
                </Fragment>
              ) : isDraftSection(diff.target) ? (
                <Fragment key={index}>
                  <div className="col-span-full">{diff.description}</div>
                </Fragment>
              ) : null
            )}
          </Fragment>
        ))}
      </div>
    </div>
  )
}
