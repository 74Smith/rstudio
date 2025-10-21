import { test, describe, expect } from "vitest"
import { OAuthDetailsDialog } from "./oauth_details_dialog"
import { render } from "@/test/utils"
import type { ZodCustomOAuthIntegration, ZodOAuthIntegration } from "@/lib/api/schemas"

const github = (): ZodCustomOAuthIntegration => ({
  type: "custom",
  name: "github",
  uid: "unique id",
  display_name: "GitHub",
  client_id: "Ov1233456789abcdefgh",
  client_secret: "abcdef0123456789",
  issuer: "https://github.com/login/oauth",
  auth_url: "https://github.com/login/oauth/authorize",
  token_url: "https://github.com/login/oauth/access_token",
  authenticated: false,
  scopes: ["user"]
})

describe("smoke tests", () => {
  test.each<ZodOAuthIntegration>([
    github(),
    {
      type: "snowflake",
      account_id: "posit-software-pbc-dev",
      client_id: "NKMV",
      issuer: "https://posit-software-pbc-dev.snowflakecomputing.com/oauth",
      auth_url: "https://posit-software-pbc-dev.snowflakecomputing.com/oauth/authorize",
      token_url: "https://posit-software-pbc-dev.snowflakecomputing.com/oauth/token-request",
      display_name: "POSIT_SOFTWARE_PBC_DEV"
    },
    {
      type: "databricks",
      name: "main",
      url: "https://rstudio-partner-posit-default.cloud.databricks.com",
      auth_url: "https://rstudio-partner-posit-default.cloud.databricks.com/oidc/v1/authorize",
      token_url: "https://rstudio-partner-posit-default.cloud.databricks.com/oidc/v1/token",
      authenticated: false,
      client_id: "b043a0b6-7ec0-4862-a3e8-3db21b38287a"
    }
  ])("smoke test", (details) => {
    render(<OAuthDetailsDialog {...details} />)
  })
})

test("shows uid field when available", () => {
  const { getByText } = render(<OAuthDetailsDialog {...github()} defaultOpen />)
  expect(getByText("Integration ID")).not.toBeNull()
})

test("hides uid field when unavailable", () => {
  const { queryByText } = render(<OAuthDetailsDialog {...github()} uid={undefined} defaultOpen />)
  expect(queryByText("Integration ID")).toBeNull()
})
