import type { Meta, StoryObj } from "@storybook/react-vite"
import { http, HttpResponse } from "msw"
import { GeneralPage } from "./general_page"
import { CredentialsPage } from "./credentials_page"
import { SettingsProvider } from "@/lib/settings"
import { CredentialsProvider } from "@/credentials/credentials_provider"
import { TEST_ROLE_ARNS, TEST_INSTANCES, TEST_ACCOUNTS, TEST_ROLES } from "@/test/handlers"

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
  http.post("/api/server/aws_roles", () =>
    HttpResponse.json({
      result: true,
      role_arns: !aws ? [] : TEST_ROLE_ARNS()
    })
  ),
  http.post("/api/server/databricks_instances", () =>
    HttpResponse.json({
      result: true,
      instances: !databricks ? [] : TEST_INSTANCES()
    })
  ),
  http.post("/api/server/snowflake_accounts", () =>
    HttpResponse.json({
      result: true,
      accounts: !snowflake ? [] : TEST_ACCOUNTS()
    })
  ),
  http.post("/api/server/snowflake_roles", () =>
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

export const ProviderErrors: Story = {
  parameters: {
    msw: {
      handlers: [
        http.post("/api/server/databricks_instances", () =>
          HttpResponse.json({
            result: true,
            error: { message: "this is a databricks provider-level error" },
            instances: TEST_INSTANCES()
          })
        ),
        http.post("/api/server/snowflake_accounts", () =>
          HttpResponse.json({
            result: true,
            error: { message: "this is a snowflake provider-level error" },
            accounts: TEST_ACCOUNTS()
          })
        ),
        http.post("/api/server/oauth_integrations", () =>
          HttpResponse.json({
            result: true,
            providers: [
              {
                type: "custom",
                error: { message: "custom oauth integrations provider-level error" },
                integrations: []
              }
            ]
          })
        )
      ]
    }
  }
}

export const CredentialErrors: Story = {
  parameters: {
    msw: {
      handlers: [
        http.post("/api/server/databricks_instances", () =>
          HttpResponse.json({
            result: true,
            instances: TEST_INSTANCES().filter((int) => int.name !== "aws")
          })
        ),
        http.post("/api/server/snowflake_accounts", () =>
          HttpResponse.json({
            result: true,
            accounts: TEST_ACCOUNTS()
          })
        ),
        http.post("/api/server/oauth_integrations", () =>
          HttpResponse.json({
            result: true,
            providers: [
              {
                type: "databricks",
                error: { message: "looks like there's been a change of plans" },
                integrations: [
                  {
                    type: "databricks",
                    name: "aws",
                    display_name: "Example",
                    url: "https://my-databricks-instance.com",
                    auth_url: "https://my-databricks-instance.com/oidc/v1/authorize",
                    token_url: "https://my-databricks-instance.com/oidc/v1/token",
                    authenticated: false,
                    client_id: "45e11c54-4ba1-44a9-8868-967ff7038d53",
                    error: { message: "this is an uh oh" }
                  }
                ]
              },
              {
                type: "custom",
                integrations: [
                  {
                    type: "custom",
                    name: "github",
                    uid: "unique id",
                    display_name: "GitHub",
                    client_id: "Ov1233456789abcdefgh",
                    client_secret: "abcdef0123456789",
                    auth_url: "https://github.com/login/oauth/authorize",
                    token_url: "https://github.com/login/oauth/access_token",
                    authenticated: false,
                    scopes: ["user"],
                    error: { message: "uh oh" }
                  }
                ]
              }
            ]
          })
        )
      ]
    }
  }
}
