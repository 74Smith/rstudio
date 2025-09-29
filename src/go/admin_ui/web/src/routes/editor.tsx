import { createFileRoute, useNavigate } from "@tanstack/react-router"
import { EditorPage } from "@/pages/editor_page"
import z from "zod"

const rootSearchSchema = z.object({
  key: z.string().optional(),
  preview: z.boolean().optional()
})

export const Route = createFileRoute("/editor")({
  component: Editor,
  validateSearch: rootSearchSchema
})

export function Editor() {
  const navigate = useNavigate()

  const { key, preview } = Route.useSearch()

  const handleOnPreview = async () => {
    navigate({ to: "/editor", search: { key, preview: true } })
  }

  const handleOnClosePreview = () => {
    navigate({ to: "/editor", search: { key, preview: undefined } })
  }

  return (
    <EditorPage
      searchKey={key}
      previewingChanges={!!preview}
      handleOnPreview={handleOnPreview}
      handleOnClosePreview={handleOnClosePreview}
    />
  )
}
