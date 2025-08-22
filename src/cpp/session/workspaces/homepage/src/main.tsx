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

if (localStorage.getItem("use-legacy-homepage") === "true") {
  const url = new URL(window.location.href)
  const match = /(\/)(s)(\/[a-zA-Z0-9]{21}\/workspaces\/)/.exec(window.location.pathname)
  if (match && match.length === 4) {
    url.pathname = window.location.pathname.slice(0, match.index) + match[1] + "n" + match[3]
    window.location.href = url.toString()
  }
}
