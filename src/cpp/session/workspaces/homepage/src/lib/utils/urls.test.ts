import { expect, test } from "vitest"
import { docUrlWorkbenchLicenses } from "./urls"

test.each([
  { version: "2023.06.0-12345", expected: "https://docs.posit.co/ide/licenses/2023.06.0" },
  { version: "2025.07.999-dev+999.pro9", expected: "https://docs.posit.co/ide/licenses/2025.07.999" }
])("docUrlWorkbenchLicenses for version $version", ({ version, expected }) => {
  expect(docUrlWorkbenchLicenses(version)).toBe(expected)
})
