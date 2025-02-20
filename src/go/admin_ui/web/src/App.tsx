import { ConfigWorkarea } from "@/config_workarea/ConfigWorkarea"
import "./App.css"
import { ClientProvider } from "./client_provider"

export function App() {
  return (
    <ClientProvider>
      <div className="flex min-h-screen flex-col">
        <header className="bg-background/95 supports-[backdrop-filter]:bg-background sticky top-0 w-full border-b backdrop-blur">
          Workbench Admin UI
        </header>
        <main className="flex-1">
          <ConfigWorkarea />
        </main>
        <footer />
      </div>
    </ClientProvider>
  )
}
