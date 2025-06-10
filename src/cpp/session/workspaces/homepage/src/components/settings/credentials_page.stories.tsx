import type { Meta, StoryObj } from "@storybook/react"
import { GeneralPage } from "./general_page"
import { SettingsProvider } from "@/lib/settings/settings_provider"
import { CredentialsPage } from "./credentials_page"
import { CredentialsProvider } from "@/credentials/credentials_provider"
import { http, HttpResponse } from "msw"
import { TEST_ROLE_ARNS } from "@/credentials/aws"
import { TEST_INSTANCES } from "@/credentials/databricks"
import { TEST_ACCOUNTS, TEST_ROLES } from "@/credentials/snowflake"

// More on how to set up stories at: https://storybook.js.org/docs/writing-stories#default-export
const meta = {
  title: "Settings/Credentials Page",
  component: CredentialsPage,
  decorators: [
    (Story) => {
      return (
        <SettingsProvider>
          <CredentialsProvider>
            <Story />
          </CredentialsProvider>
        </SettingsProvider>
      )
    }
  ]
} satisfies Meta<typeof GeneralPage>

export default meta
type Story = StoryObj<typeof meta>

const successfulHandlers = ({
  aws,
  databricks,
  snowflake
}: Partial<{ aws: boolean; databricks: boolean; snowflake: boolean }>) => [
  http.post("/api/creds/aws_roles", () =>
    HttpResponse.json({
      result: true,
      role_arns: !aws ? [] : TEST_ROLE_ARNS()
    })
  ),
  http.post("/api/creds/databricks_instances", () =>
    HttpResponse.json({
      result: true,
      instances: !databricks ? [] : TEST_INSTANCES()
    })
  ),
  http.post("/api/creds/snowflake_accounts", () =>
    HttpResponse.json({
      result: true,
      accounts: !snowflake ? [] : TEST_ACCOUNTS()
    })
  ),
  http.post("/api/creds/snowflake_roles", () =>
    HttpResponse.json({
      result: true,
      roles: !snowflake ? [] : TEST_ROLES(),
      refresh_allowed: true
    })
  )
]

export const Default: Story = {
  parameters: {
    msw: {
      handlers: [...successfulHandlers({ aws: true, databricks: true, snowflake: true })]
    }
  }
}

export const NoCreds: Story = {
  parameters: {
    msw: {
      handlers: [...successfulHandlers({})]
    }
  }
}
