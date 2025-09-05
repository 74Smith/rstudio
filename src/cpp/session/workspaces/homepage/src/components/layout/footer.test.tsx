import { describe, it } from "vitest"
import { Footer } from "./footer"
import { render } from "@/test/utils"

describe("Footer", () => {
  it("smoke test", async () => {
    const { getByText } = render(
      <Footer
        debugBuild={false}
        copyrightYear={"2025"}
        commit={"90112376171cfdcc5f80a1728204112dea1d5756"} // pragma: allowlist secret
        version={"2025.08.999-dev+999.pro9"}
        releaseName={"Cucumber Sunflower"}
        userLimitStatus={0}
      />
    )

    // This is what the footer should look like
    getByText("Posit Workbench 2025.08.999-dev+999.pro9, “Cucumber Sunflower” (90112376).", {
      trim: true
    })
  })
})
