import { Sidebar } from "@/components/sidebar"
import { useSchemaQuery } from "@/lib/queries"
import { useDataStore } from "@/lib/store"
import { useSearchParams } from "react-router"

export function EditorPage() {
  const [searchParams] = useSearchParams()
  const key = searchParams.get("key")

  const { isPending, isError } = useSchemaQuery()
  const { schema } = useDataStore()

  const { draftValues, updateValue, insertValue, clearValue } = useDataStore()

  if (isPending) {
    return <div>Loading...</div>
  }

  if (isError) {
    return <div>Error!</div>
  }

  return (
    <div className="flex flex-row">
      <Sidebar schema={schema} />
      <div className="flex-1">
        <div>Editor Page: {key}</div>

        <div>{JSON.stringify(draftValues, null, 2)}</div>

        <form>
          <input
            type="text"
            value={(draftValues.ping && draftValues.ping.value) ?? ""}
            onChange={(e) => {
              updateValue("ping", e.target.value)
            }}
          />

          <div
            onClick={() => {
              insertValue("ping", "pong")
            }}
          >
            Click me to add a "ping" field.
          </div>

          <div
            onClick={() => {
              clearValue("ping")
            }}
          >
            Click me to remove a "ping" field.
          </div>

          <div
            onClick={() => {
              const r = Math.round(Math.random() * 100).toString()
              insertValue(`foo${r}`, `value${r}`)
            }}
          >
            Click me to add a random field
          </div>
        </form>
      </div>
    </div>
  )
}
