import { createFileRoute } from "@tanstack/react-router"
import { GeneralPage } from "@/components/settings/general_page"

export const Route = createFileRoute("/settings/")({
  component: GeneralPage
})
