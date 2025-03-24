import { useEffect } from "react"
import "./App.css"

export function App() {
  useEffect(() => {
    window.location.assign("editor?key=root.distributedWorkloads")
  })

  return (
    <div className="flex min-h-screen flex-col">
      <header>Workbench Admin UI</header>
    </div>
  )
}
