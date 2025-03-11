import { Sidebar } from "@/components/sidebar"
import { ConfigEditor } from "@/config_workarea/editor"
import { MainToolbar } from "@/config_workarea/main_toolbar"
import { MOCK_RESOURCE_LIMIT } from "@/lib/mocks"
import { useConfigQuery, useSaveConfig, useSchemaQuery, useStatusQuery, useValidateConfig } from "@/lib/queries"
import { useDataStore } from "@/lib/store"
import { useSearchParams } from "react-router"

export function EditorPage() {
  const [searchParams] = useSearchParams()
  const key = searchParams.get("key")

  const { isPending, isError } = useSchemaQuery()
  const { isPending: configIsPending } = useConfigQuery()
  const { isPending: statusIsPending } = useStatusQuery()
  const { schema, config } = useDataStore()
  const {
    mutate: save,
    isError: isSaveError,
    isPending: isSavePending,
    isSuccess: isSaveSuccess,
    reset: resetSave
  } = useSaveConfig()
  const {
    mutate: validate,
    isError: isValidateError,
    isPending: isValidatePending,
    isSuccess: isValidateSuccess,
    reset: resetValidate
  } = useValidateConfig()

  const { updateValue, insertSection, clearValue, removeSection, setDraft } = useDataStore()

  if (configIsPending || isPending) {
    return <div>Loading...</div>
  }

  if (isError) {
    return <div>Error!</div>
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
        <MainToolbar pending={statusIsPending} />
      </div>
      <div className="overflow-auto" style={{ gridArea: "main-content" }}>
        <ConfigEditor
          config={config}
          schema={schema}
          filter={key?.split(".") ?? []}
          onChange={(s) => {
            setDraft(s)
          }}
        />

        <form>
          <div
            onClick={() => {
              updateValue(
                ["workbench", "distributedWorkloads", "local", "resourceLimits", "*", "allow-custom-resources"],
                true
              )
            }}
          >
            Click me to update "distributedWorkloads.local.resourceLimits.*.allow-custom-resources" to "true"
          </div>

          <div
            onClick={() => {
              clearValue(["workbench", "distributedWorkloads", "local", "resourceProfiles", "medium", "name"])
            }}
          >
            Click me to remove a "distributedWorkloads.local.resourceProfiles.medium.name" field.
          </div>

          <div
            onClick={() => {
              removeSection(["workbench", "distributedWorkloads", "local", "resourceLimits", "@posit-super-users"])
            }}
          >
            Remove distributedWorkloads.local.resourceLimits.@posit-super-users
          </div>
          <div
            onClick={() => {
              insertSection(
                ["workbench", "distributedWorkloads", "local", "resourceLimits"],
                "@posit-super-users",
                MOCK_RESOURCE_LIMIT
              )
            }}
          >
            Click me to add a new Resource Limit named "@posit-super-users"
          </div>
          <div
            onClick={() => {
              // Disable while pending
              if (isSavePending) {
                return
              }

              // Click to reset after success or failure. Actual implementation will be dependent on the UX.
              if (isSaveError || isSaveSuccess) {
                resetSave()
                return
              }

              save()
            }}
          >
            {isSavePending
              ? "Saving..."
              : isSaveSuccess
                ? "Saved! Click to reset."
                : isSaveError
                  ? `Something went wrong. Click to reset.`
                  : "Save"}
          </div>
          <div
            onClick={() => {
              // Disable while pending
              if (isValidatePending) {
                return
              }

              // Click to reset after success or failure. Actual implementation will be dependent on the UX.
              if (isValidateError || isValidateSuccess) {
                resetValidate()
                return
              }

              validate()
            }}
          >
            {isValidatePending
              ? "Validating..."
              : isValidateSuccess
                ? "Valid! Click to reset."
                : isValidateError
                  ? `Not Valid! Click to reset`
                  : "Validate"}
          </div>
        </form>
      </div>
    </div>
  )
}
