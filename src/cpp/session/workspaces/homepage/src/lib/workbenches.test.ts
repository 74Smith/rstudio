import { describe, test, expect } from "vitest"
import { JupyterLab, JupyterNotebook, Positron, RStudio, VSCode, workbenchName } from "./workbenches"

describe("workbench name", () => {
  test("Positron", () => {
    expect(workbenchName(Positron)).toBe("Positron Pro")
  })
  test("RStudio", () => {
    expect(workbenchName(RStudio)).toBe("RStudio Pro")
  })
  test("JupyterLab", () => {
    expect(workbenchName(JupyterLab)).toBe("JupyterLab")
  })
  test("JupyterNotebook", () => {
    expect(workbenchName(JupyterNotebook)).toBe("Jupyter Notebook")
  })
  test("VSCode", () => {
    expect(workbenchName(VSCode)).toBe("VS Code")
  })
})
