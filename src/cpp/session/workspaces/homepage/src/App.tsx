import { useState } from "react"
import "./App.css"
import { Button } from "@/components/ui/button"

function App() {
  const [count, setCount] = useState(0)
  return (
    <>
      <div className="bg-bermuda text-2xl underline">Homepage</div>
      <div>{count}</div>
      <Button
        onClick={() => {
          setCount(count + 1)
        }}
      >
        Click me
      </Button>
    </>
  )
}

export default App
