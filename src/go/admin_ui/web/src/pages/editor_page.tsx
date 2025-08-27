import { Sidebar } from "@/components/sidebar"
import { TopNav } from "@/components/top_nav"
import { ChangesPreview } from "@/config_workarea/changes_preview"
import { ConfigEditor } from "@/config_workarea/editor"
import { MainToolbar } from "@/config_workarea/main_toolbar"
import { WorkbenchLogo } from "@/icons/workbench"
import { useConfigQuery, useSaveConfig, useSchemaQuery, useValidateConfig } from "@/lib/queries"
import { useAnyVersionMismatchError, useDataStore } from "@/lib/store"
import { toast } from "sonner"

export interface EditorProps {
  searchKey?: string
  previewingChanges: boolean
  handleOnPreview: () => void | Promise<void>
  handleOnClosePreview: () => void | Promise<void>
}

export function EditorPage({ searchKey, previewingChanges, handleOnPreview, handleOnClosePreview }: EditorProps) {
  const { mutateAsync: saveMutate } = useSaveConfig()
  const { mutateAsync: validateMutate } = useValidateConfig()

  const { isPending, isError } = useSchemaQuery()
  const { isPending: configIsPending, isError: configIsError, error: configError } = useConfigQuery()
  const { schema, config, setDraft } = useDataStore()

  const hasVersionMismatchError = useAnyVersionMismatchError()

  const onPreview = async () => {
    try {
      await validateMutate()
    } catch (_) {
      toast.error("There was an unexpected error validating your changes.", { richColors: true })
    }

    handleOnPreview()
  }

  const handleOnSave = async () => {
    // Will throw on failure
    try {
      await saveMutate()

      // Success
      toast.success("Changes saved!", {
        richColors: true,
        description: "Deploy Changes to see the updated values take effect."
      })
      handleOnClosePreview()
    } catch (_) {
      // Error
      toast.error("There was an unexpected error saving your changes.", { richColors: true })
    }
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
    <div className="flex px-12">
      <div className="w-60">
        <div className="relative my-2 size-10">
          <WorkbenchLogo hidePosit hideWorkbench size={null} className="absolute left-0 top-0 h-full" />
        </div>
        <h1 className="w-50 relative pb-5 text-3xl">
          Configuration
          <div className="bg-primary text-primary-foreground absolute bottom-1 right-2 rounded-full px-2 py-[0.1rem] text-[0.75rem]">
            PREVIEW
          </div>
        </h1>
        <Sidebar schema={schema} searchKey={searchKey} />
      </div>
      <div className="flex-1 pb-20">
        <TopNav active="Config" base="../../" />
        <MainToolbar
          previewingChanges={previewingChanges}
          onPreview={() => {
            onPreview()
          }}
          onClosePreview={handleOnClosePreview}
          onSave={handleOnSave}
          className="sticky top-0"
        />
        {hasVersionMismatchError && (
          <div className="my-1 rounded-md border-2 border-red-600 bg-red-600/20 px-3 py-2">
            <p>
              There is a version mismatch between the current displayed configuration and the server configuration.
              Please reload the page to update to the latest configuration.
            </p>
          </div>
        )}
        {previewingChanges ? (
          <ChangesPreview />
        ) : (
          <ConfigEditor
            config={config}
            filter={searchKey?.split(".") ?? []}
            onChange={(s) => {
              setDraft(s)
            }}
          />
        )}
      </div>
    </div>
  )
}
