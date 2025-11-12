import { describe, it, expect, beforeEach, afterEach, vi } from "vitest"
import userEvent from "@testing-library/user-event"
import { GeneralPage } from "./general_page"
import { render, screen } from "@/test/utils"

// Mock window.location.reload
const mockReload = vi.fn()
Object.defineProperty(window, "location", {
  value: {
    reload: mockReload
  },
  writable: true
})

describe("GeneralPage Homepage Switching", () => {
  let mockMeta: HTMLMetaElement

  beforeEach(() => {
    localStorage.clear()
    mockReload.mockClear()

    // Create admin meta tag
    mockMeta = document.createElement("meta")
    mockMeta.name = "admin_use_legacy_homepage"
    document.head.appendChild(mockMeta)
  })

  afterEach(() => {
    localStorage.clear()
    mockMeta.parentNode?.removeChild(mockMeta)
  })

  it("renders the homepage switching section", () => {
    render(<GeneralPage />)

    // Should show the homepage section
    expect(screen.getByText("Default Homepage")).toBeInTheDocument()
    expect(screen.getByText("Use the legacy homepage by default")).toBeInTheDocument()
    expect(screen.getByText("Switch to Legacy Homepage")).toBeInTheDocument()
  })

  it("should set localStorage and reload when clicking 'Switch to Legacy Homepage'", async () => {
    const user = userEvent.setup()
    render(<GeneralPage />)

    const switchButton = screen.getByText("Switch to Legacy Homepage")
    await user.click(switchButton)

    // Should set localStorage to 'true'
    expect(localStorage.getItem("use-legacy-homepage")).toBe("true")

    // Should reload the page
    expect(mockReload).toHaveBeenCalledOnce()
  })

  it("should work when localStorage already has new homepage preference", async () => {
    localStorage.setItem("use-legacy-homepage", "false")

    const user = userEvent.setup()
    render(<GeneralPage />)

    const switchButton = screen.getByText("Switch to Legacy Homepage")
    await user.click(switchButton)

    // Should change from 'false' to 'true'
    expect(localStorage.getItem("use-legacy-homepage")).toBe("true")
    expect(mockReload).toHaveBeenCalledOnce()
  })

  it("should work when no previous localStorage preference exists", async () => {
    // No localStorage entry

    const user = userEvent.setup()
    render(<GeneralPage />)

    const switchButton = screen.getByText("Switch to Legacy Homepage")
    await user.click(switchButton)

    // Should set to 'true'
    expect(localStorage.getItem("use-legacy-homepage")).toBe("true")
    expect(mockReload).toHaveBeenCalledOnce()
  })

  it("should override admin default when user makes explicit choice", async () => {
    mockMeta.content = "false" // Admin default: new homepage

    const user = userEvent.setup()
    render(<GeneralPage />)

    const switchButton = screen.getByText("Switch to Legacy Homepage")
    await user.click(switchButton)

    // Should explicitly set to 'true' to override admin default
    expect(localStorage.getItem("use-legacy-homepage")).toBe("true")
    expect(mockReload).toHaveBeenCalledOnce()
  })

  it("should work regardless of admin setting", async () => {
    mockMeta.content = "true" // Admin default: legacy homepage

    const user = userEvent.setup()
    render(<GeneralPage />)

    const switchButton = screen.getByText("Switch to Legacy Homepage")
    await user.click(switchButton)

    // Should still set explicit user choice
    expect(localStorage.getItem("use-legacy-homepage")).toBe("true")
    expect(mockReload).toHaveBeenCalledOnce()
  })

  // Test integration with preference hierarchy
  describe("Integration with preference hierarchy", () => {
    function shouldUseLegacyHomepage(): boolean {
      const userChoice = localStorage.getItem("use-legacy-homepage")
      if (userChoice !== null) {
        return userChoice === "true"
      }

      const adminUseLegacyHomepage = document
        .querySelector('meta[name="admin_use_legacy_homepage"]')
        ?.getAttribute("content")
      return adminUseLegacyHomepage === "true"
    }

    it("should result in legacy homepage being used after clicking switch", async () => {
      mockMeta.content = "false" // Admin default: new homepage
      localStorage.setItem("use-legacy-homepage", "false") // User currently prefers new

      const user = userEvent.setup()
      render(<GeneralPage />)

      // Before clicking - should prefer new homepage
      expect(shouldUseLegacyHomepage()).toBe(false)

      const switchButton = screen.getByText("Switch to Legacy Homepage")
      await user.click(switchButton)

      // After clicking - should prefer legacy homepage due to explicit user choice
      expect(shouldUseLegacyHomepage()).toBe(true)
    })
  })
})
