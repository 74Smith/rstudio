import { Sidebar } from "@/components/sidebar"
import { TopNav } from "@/components/top_nav"
import { ChangesPreview } from "@/config_workarea/changes_preview"
import { ConfigEditor } from "@/config_workarea/editor"
import { MainToolbar } from "@/config_workarea/main_toolbar"
import { useConfigQuery, useSchemaQuery, useStatusQuery } from "@/lib/queries"
import { useDataStore } from "@/lib/store"
import { useSearchParams } from "react-router"

export function EditorPage() {
  const [searchParams, setSearchParams] = useSearchParams()
  const key = searchParams.get("key")
  const previewingChanges = searchParams.get("preview") === "true"

  const { isPending, isError } = useSchemaQuery()
  const { isPending: configIsPending, isError: configIsError, error: configError } = useConfigQuery()
  const { isPending: statusIsPending } = useStatusQuery()
  const { schema, config, setDraft } = useDataStore()

  const handleOnPreview = () => {
    setSearchParams((searchParams) => {
      searchParams.set("preview", "true")
      return searchParams
    })
  }

  const handleOnClosePreview = () => {
    setSearchParams((searchParams) => {
      searchParams.delete("preview", "true")
      return searchParams
    })
  }

  if (isError || configIsError) {
    return (
      <>
        <div>Error!</div>
        <div>{JSON.stringify(configError)}</div>
      </>
    )
  }

  if (configIsPending || isPending) {
    return <div>Loading...</div>
  }

  return (
    <div className="flex max-w-5xl px-10">
      <div className="w-56">
        <h1 className="py-5 text-3xl">Configuration</h1>
        <Sidebar schema={schema} />
      </div>
      <div className="flex-1 pb-20">
        <TopNav active="Config" base="../../" />
        <MainToolbar
          previewingChanges={previewingChanges}
          pending={statusIsPending}
          onPreview={handleOnPreview}
          onClosePreview={handleOnClosePreview}
          className="sticky top-0"
        />

        {previewingChanges ? (
          <ChangesPreview />
        ) : (
          <ConfigEditor
            config={config}
            schema={schema}
            filter={key?.split(".") ?? []}
            onChange={(s) => {
              setDraft(s)
            }}
          />
        )}
      </div>
    </div>
  )
}
