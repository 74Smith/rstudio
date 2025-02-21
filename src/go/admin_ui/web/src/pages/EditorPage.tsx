import { Sidebar } from "@/components/sidebar"
import { useSchemaQuery } from "@/lib/queries"
import { useDataStore } from "@/lib/store"
import { useSearchParams } from "react-router"

export function EditorPage() {
  const [searchParams] = useSearchParams()
  const key = searchParams.get("key")

  const { isPending, isError } = useSchemaQuery()
  const { schema } = useDataStore()

  if (isPending) {
    return <div>Loading...</div>
  }

  if (isError) {
    return <div>Error!</div>
  }

  return (
    <div className="flex flex-row">
      <Sidebar schema={schema} />
      <div className="flex-1">Editor Page: {key}</div>
    </div>
  )
}
