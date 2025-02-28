import { expect, test, describe, vitest } from "vitest"
import { render } from "@testing-library/react"
import { userEvent } from "@testing-library/user-event"
import { StringListInput } from "./string_list_input"

describe("default and empty states", () => {
  test("Renders empty input given undefined value", () => {
    const output = render(<StringListInput value={undefined} />)

    const inputs = output.container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })

  test("Renders empty input given empty array", () => {
    const output = render(<StringListInput value={[]} />)

    const inputs = output.container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })

  test("Renders empty input given array with empty string", () => {
    const output = render(<StringListInput value={[""]} />)

    const inputs = output.container.querySelectorAll("input")

    expect(inputs).toHaveLength(1)
  })
})

describe("adding, updating, and removing items", () => {
  test("Add item to empty input", async () => {
    const onChange = vitest.fn()
    const output = render(<StringListInput onChange={onChange} />)

    const add = output.getByLabelText("Add item")

    await userEvent.click(add)

    // The field always has an array with at least one value,
    // so add call will result in an array with two empty values
    expect(onChange).toHaveBeenCalledWith(["", ""])
  })

  test("Add item to input with values", async () => {
    const onChange = vitest.fn()
    const output = render(<StringListInput value={["a", "b"]} onChange={onChange} />)

    const add = output.getByLabelText("Add item")

    await userEvent.click(add)

    // The field always has an array with at least one value,
    // so add call will result in an array with two empty values
    expect(onChange).toHaveBeenCalledWith(["a", "b", ""])
  })

  test("Can remove an item", async () => {
    const onChange = vitest.fn()
    const output = render(<StringListInput value={["a", "b", "c"]} onChange={onChange} />)

    const remove = output.container.querySelector('input + button[aria-label="Remove item 2"]')
    if (!remove) throw new Error("Remove button not found")

    await userEvent.click(remove)

    expect(onChange).toHaveBeenCalledWith(["a", "c"])
  })

  test("Can update an item", async () => {
    const onChange = vitest.fn()
    const output = render(<StringListInput value={["a", "b", "c"]} onChange={onChange} />)

    const input = output.container.querySelector("input")
    if (!input) throw new Error("Input not found")

    await userEvent.type(input, "d")

    expect(onChange).toHaveBeenCalledWith(["ad", "b", "c"])
  })
})
