import { createFileRoute } from "@tanstack/react-router"
import { CredentialsPage } from "@/components/settings/credentials_page"

export const Route = createFileRoute("/settings/credentials")({
  component: CredentialsPage
})
