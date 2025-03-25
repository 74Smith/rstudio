import { Sidebar } from "@/components/sidebar"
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
    <div
      className="absolute inset-0 gap-1"
      style={{
        display: "grid",
        gridTemplateAreas: `"sidebar main-toolbar" "sidebar main-content"`,
        gridTemplateColumns: "max-content 1fr",
        gridTemplateRows: "max-content 1fr"
      }}
    >
      <div style={{ gridArea: "sidebar" }}>
        <Sidebar schema={schema} />
      </div>
      <div style={{ gridArea: "main-toolbar" }}>
        <MainToolbar
          previewingChanges={previewingChanges}
          pending={statusIsPending}
          onPreview={handleOnPreview}
          onClosePreview={handleOnClosePreview}
        />
      </div>
      <div className="overflow-auto" style={{ gridArea: "main-content" }}>
        {previewingChanges ? (
          <ChangesPreview />
        ) : (
          <>
            <ConfigEditor
              config={config}
              schema={schema}
              filter={key?.split(".") ?? []}
              onChange={(s) => {
                setDraft(s)
              }}
            />
          </>
        )}
      </div>
    </div>
  )
}
