import { BrowserRouter, Navigate, Route, Routes } from "react-router"
import "./App.css"
import { ClientProvider } from "./client_provider"
import { NotFoundPage } from "./NotFoundPage"
import { EditorPage } from "./pages/EditorPage"

import { QueryClient, QueryClientProvider } from "@tanstack/react-query"

const queryClient = new QueryClient()

export function App() {
  return (
    <QueryClientProvider client={queryClient}>
      <ClientProvider>
        <BrowserRouter basename={import.meta.env.BASE_URL}>
          <Routes>
            <Route path="/editor" Component={EditorPage} />
            <Route path="/" Component={() => <Navigate to="/editor" />} />
            <Route path="*" Component={NotFoundPage} />
          </Routes>
        </BrowserRouter>
      </ClientProvider>
    </QueryClientProvider>
  )
}
