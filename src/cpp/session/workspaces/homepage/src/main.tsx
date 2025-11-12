import { StrictMode } from "react"
import { createRoot } from "react-dom/client"
import "./index.css"
import App from "./app.tsx"

// eslint-disable-next-line @typescript-eslint/no-non-null-assertion
createRoot(document.getElementById("root")!).render(
  <StrictMode>
    <App />
  </StrictMode>
)

// Determine if user should see legacy homepage based on preference hierarchy:
// 1. Explicit user choice (localStorage) - highest priority
// 2. Admin default (adminUseLegacyHomepage server setting)
// 3. System default (new homepage)

function shouldUseLegacyHomepage(): boolean {
  // Check for explicit user choice first
  const userChoice = localStorage.getItem("use-legacy-homepage")
  if (userChoice !== null) {
    return userChoice === "true"
  }

  // Check admin default (this will be set by the server when useLegacyHomepage=true)
  const adminUseLegacyHomepage = document
    .querySelector('meta[name="admin_use_legacy_homepage"]')
    ?.getAttribute("content")
  return adminUseLegacyHomepage === "true"
}

if (shouldUseLegacyHomepage()) {
  const url = new URL(window.location.href)
  const match = /(\/)(s)(\/[a-zA-Z0-9]{21}\/workspaces\/)/.exec(window.location.pathname)
  if (match && match.length === 4) {
    url.pathname = window.location.pathname.slice(0, match.index) + match[1] + "n" + match[3]
    window.location.href = url.toString()
  }
}
