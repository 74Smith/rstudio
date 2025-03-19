import { NotFoundPage } from "@/NotFoundPage.tsx"
import { StrictMode } from "react"
import { createRoot } from "react-dom/client"
import { BrowserRouter, Route, Routes } from "react-router"
import { App } from "./App.tsx"
import "./index.css"

import { EditorPage } from "@/pages/EditorPage.tsx"

import { QueryClient, QueryClientProvider } from "@tanstack/react-query"

const queryClient = new QueryClient()

// eslint-disable-next-line @typescript-eslint/no-non-null-assertion
createRoot(document.getElementById("root")!).render(
  <StrictMode>
    <QueryClientProvider client={queryClient}>
      <BrowserRouter basename={import.meta.env.BASE_URL}>
        <Routes>
          <Route path="/" Component={App} />
          <Route path="/editor" Component={EditorPage} />
          <Route path="*" Component={NotFoundPage} />
        </Routes>
      </BrowserRouter>
    </QueryClientProvider>
  </StrictMode>
)
