import { useState } from "react"
import "./App.css"
import { Button } from "@/components/ui/button"

function App() {
  const [count, setCount] = useState(0)

  return (
    <>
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
    </>
  )
}

export default App
