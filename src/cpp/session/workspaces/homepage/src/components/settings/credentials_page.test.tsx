import { describe, it } from "vitest"
import { CredentialsPage } from "./credentials_page"
import { render } from "@/test/utils"

describe("CredentialsPage component", () => {
  it("smoke test", () => {
    render(<CredentialsPage />)
  })
})
