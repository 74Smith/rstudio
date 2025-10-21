import type { Meta, StoryObj } from "@storybook/react-vite"
import { Toaster } from "sonner"
import { OAuthDetailsDialog } from "./oauth_details_dialog"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const editorMeta = {
  title: "OAuth/Dialogs",
  component: OAuthDetailsDialog,
  parameters: {
    layout: "centered"
  },
  args: {
    defaultOpen: true
  }
} satisfies Meta<typeof OAuthDetailsDialog>

export default editorMeta
type OAuthDialogStory = StoryObj<typeof editorMeta>

export const Default: OAuthDialogStory = {
  decorators: [
    (Story) => (
      <>
        <Toaster />
        <Story />
      </>
    )
  ],
  args: {
    type: "custom",
    display_name: "GitHub",
    uid: "uid value",
    client_id: "client id value",
    issuer: "https://issuer.url",
    auth_url: "https://auth.url",
    token_url: "https://token.url",
    authenticated: false,
    scopes: ["all permissions", "all whatever"]
  }
}

export const DefaultNoUid: OAuthDialogStory = {
  decorators: [
    (Story) => (
      <>
        <Toaster />
        <Story />
      </>
    )
  ],
  args: {
    type: "custom",
    display_name: "GitHub",
    client_id: "client id value",
    issuer: "https://issuer.url",
    auth_url: "https://auth.url",
    token_url: "https://token.url",
    authenticated: false,
    scopes: []
  }
}

export const Databricks: OAuthDialogStory = {
  decorators: [
    (Story) => (
      <>
        <Toaster />
        <Story />
      </>
    )
  ],
  args: {
    type: "databricks",
    display_name: "Main",
    name: "main",
    uid: "uid value",
    client_id: "client id value",
    url: "https://databricks.account",
    auth_url: "https://auth.url",
    token_url: "https://token.url",
    authenticated: false,
    scopes: []
  }
}

export const Snowflake: OAuthDialogStory = {
  decorators: [
    (Story) => (
      <>
        <Toaster />
        <Story />
      </>
    )
  ],
  args: {
    type: "snowflake",
    display_name: "POSIT_PBC_DEV",
    uid: "uid value",
    client_id: "client id value",
    auth_url: "https://auth.url",
    token_url: "https://token.url",
    issuer: "issuer value",
    account_id: "account id value",
    scopes: []
  }
}
