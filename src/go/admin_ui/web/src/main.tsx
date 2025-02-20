import { StrictMode } from "react"
import { createRoot } from "react-dom/client"
import "./index.css"
import { App } from "./App.tsx"
import { BrowserRouter, Route, Routes } from "react-router"
import { NotFoundPage } from "./NotFoundPage.tsx"

// eslint-disable-next-line @typescript-eslint/no-non-null-assertion
createRoot(document.getElementById("root")!).render(
  <StrictMode>
    <BrowserRouter>
      <Routes>
        <Route path="/" Component={App} />
        <Route path="*" Component={NotFoundPage} />
      </Routes>
    </BrowserRouter>
  </StrictMode>
)
