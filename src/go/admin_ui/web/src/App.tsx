import {useState} from "react"
import "./App.css"
import {Button} from "@/components/ui/button"
import {ClientProvider} from "./client_provider"
import {ConfigWorkarea} from "@/config_workarea/ConfigWorkarea"

function App() {
  const [count, setCount] = useState(0)

  return (
    <ClientProvider>
      <div>
        <Button
          onClick={() => {
            setCount((count) => count + 1)
          }}
        >
          the count is {count}
        </Button>
        <p>
          Edit <code>src/App.tsx</code> and save to test HMR
        </p>
      </div>
      <ConfigWorkarea />
    </ClientProvider>
  )
}

export default App
