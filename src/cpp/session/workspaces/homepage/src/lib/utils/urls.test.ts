import { expect, test } from "vitest"
import { docUrlWorkbenchLicenses } from "./urls"

test.each([
  { version: "2023.06.0-12345", expected: "https://docs.posit.co/ide/server-pro/2023.06.0/licenses" },
  { version: "2025.07.999-dev+999.pro9", expected: "https://docs.posit.co/ide/server-pro/2025.07.999/licenses" },
  { version: "2025.09.0+369.pro13", expected: "https://docs.posit.co/ide/server-pro/2025.09.0/licenses" }
])("docUrlWorkbenchLicenses for version $version", ({ version, expected }) => {
  expect(docUrlWorkbenchLicenses(version)).toBe(expected)
})
