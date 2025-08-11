import { describe, expect, test } from "vitest"
import { mapSessionToStatus } from "./status"
import { JupyterLab, Positron, RStudio, VSCode, type Workbench } from "./workbenches"
import { MOCK_MODEL } from "@/test/handlers"

describe("mapSessionToStatus", () => {
  test("for MOCK_MODEL sessions", () => {
    const session = MOCK_MODEL.sessions[0]
    const status = mapSessionToStatus(session)

    expect(status).toEqual({
      color: "olive",
      decoration: "",
      description: "All processes are finished for this session.",
      interactionEnabled: true,
      name: "finished",
      navigationEnabled: true,
      promptRequired: true,
      title: "Finished"
    })
  })

  test.each([RStudio])("workbench %s is interactive when finished", (workbench) => {
    const session = MOCK_MODEL.sessions[0]
    const status = mapSessionToStatus({ ...session, workbench: workbench as Workbench, activity_state: "finished" })

    expect(status).toEqual({
      color: "olive",
      decoration: "",
      description: "All processes are finished for this session.",
      interactionEnabled: true,
      name: "finished",
      navigationEnabled: true,
      promptRequired: true,
      title: "Finished"
    })
  })

  test.each([VSCode, Positron, JupyterLab])("workbench %s is not interactive when finished", (workbench) => {
    const session = MOCK_MODEL.sessions[0]
    const status = mapSessionToStatus({ ...session, workbench: workbench as Workbench, activity_state: "finished" })

    expect(status).toEqual({
      color: "olive",
      decoration: "",
      description: "All processes are finished for this session.",
      interactionEnabled: false,
      name: "finished",
      navigationEnabled: false,
      promptRequired: true,
      title: "Finished"
    })
  })
})
