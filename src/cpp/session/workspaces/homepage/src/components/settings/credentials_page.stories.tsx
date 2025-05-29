import type { Meta, StoryObj } from "@storybook/react"
import { GeneralPage } from "./general_page"
import { SettingsProvider } from "@/lib/settings/settings_provider"
import { CredentialsPage } from "./credentials_page"
import { CredentialsProvider } from "@/credentials/credentials_provider"
import { http, HttpResponse } from "msw"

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
      role_arns: !aws
        ? []
        : ["roles/arn:aws:iam::123456789012:role/ExampleRole1", "roles/arn:aws:iam::123456789012:role/ExampleRole2"]
    })
  ),
  http.post("/api/creds/databricks_instances", () =>
    HttpResponse.json({
      result: true,
      instances: !databricks
        ? []
        : [
            {
              name: "main",
              url: "https://rstudio-partner-posit-default.cloud.databricks.com",
              client_id: "b043a0b6",
              scopes: ["all-apis", "offline_access"],
              auth_url: "https://rstudio-partner-posit-default.cloud.databricks.com/oidc/v1/authorize",
              token_url: "https://rstudio-partner-posit-default.cloud.databricks.com/oidc/v1/token",
              authenticated: true
            },
            {
              name: "aws",
              display_name: "Example",
              url: "https://my-databricks-instance.com",
              client_id: "45e11c54",
              scopes: ["all-apis", "offline_access"],
              auth_url: "https://my-databricks-instance.com/oidc/v1/authorize",
              token_url: "https://my-databricks-instance.com/oidc/v1/token",
              authenticated: false
            }
          ]
    })
  ),
  http.post("/api/creds/snowflake_accounts", () =>
    HttpResponse.json({
      result: true,
      accounts: !snowflake
        ? []
        : [
            {
              account_id: "duloftf-posit-software-pbc-dev",
              client_id: "NKMV",
              issuer: "https://duloftf-posit-software-pbc-dev.snowflakecomputing.com/oauth",
              auth_url: "https://duloftf-posit-software-pbc-dev.snowflakecomputing.com/oauth/authorize",
              token_url: "https://duloftf-posit-software-pbc-dev.snowflakecomputing.com/oauth/token-request",
              display_name: "POSIT_SOFTWARE_PBC_DEV"
            },
            {
              account_id: "duloftf-posit-software-pbc",
              client_id: "3bot9",
              issuer: "https://duloftf-posit-software-pbc.snowflakecomputing.com/oauth",
              auth_url: "https://duloftf-posit-software-pbc.snowflakecomputing.com/oauth/authorize",
              token_url: "https://duloftf-posit-software-pbc.snowflakecomputing.com/oauth/token-request",
              display_name: "POSIT_SOFTWARE_PBC"
            }
          ]
    })
  ),
  http.post("/api/creds/snowflake_roles", () =>
    HttpResponse.json({
      result: true,
      roles: !snowflake
        ? []
        : [
            {
              account_id: "duloftf-posit-software-pbc-dev",
              authenticated: false,
              name: '"TEST_ROLE SPACE"'
            },
            {
              account_id: "duloftf-posit-software-pbc-dev",
              authenticated: false,
              name: '"TEST_ROLE.PERIOD"'
            },
            {
              account_id: "duloftf-posit-software-pbc-dev",
              authenticated: false,
              name: "\"TEST_ROLE_'QUOTE'\""
            },
            {
              account_id: "duloftf-posit-software-pbc-dev",
              authenticated: false,
              name: '"TEST_ROLE_(╯°□°）╯︵ ┻━┻"'
            },
            {
              account_id: "duloftf-posit-software-pbc-dev",
              authenticated: false,
              name: '"TEST_ROLE_https://domain.tld?param=1&test=encoded%20value"'
            },
            {
              account_id: "duloftf-posit-software-pbc-dev",
              authenticated: false,
              name: '"TEST_ROLE_lowercase"'
            },
            {
              account_id: "duloftf-posit-software-pbc-dev",
              authenticated: true,
              name: "DEVELOPER"
            }
          ],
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
