import { describe, test, vitest, expect } from "vitest"
import { render } from "@testing-library/react"
import userEvent from "@testing-library/user-event"
import { Button } from "./button"

describe("<Button>", () => {
  test("smoke test", () => {
    render(<Button />)
  })

  test("onClick prop is called", async () => {
    const fn = vitest.fn()
    const { getByText } = render(<Button onClick={fn}>Click Me</Button>)
    const button = getByText("Click Me")

    await userEvent.click(button)

    expect(fn).toHaveBeenCalledTimes(1)
  })
})
