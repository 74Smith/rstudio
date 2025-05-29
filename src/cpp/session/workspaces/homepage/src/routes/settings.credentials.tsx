import { CredentialsPage } from "@/components/settings/credentials_page"
import { createFileRoute } from "@tanstack/react-router"

export const Route = createFileRoute("/settings/credentials")({
  component: CredentialsPage
})
