import { describe, it } from "vitest"
import { GeneralPage } from "./general_page"
import { render } from "@/test/utils"

describe("GeneralPage component", () => {
  it("smoke test", () => {
    render(<GeneralPage />)
  })
})
