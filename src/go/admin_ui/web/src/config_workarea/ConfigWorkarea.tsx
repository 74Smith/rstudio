import { BasicField } from "@/config_workarea/basic_field"
import { useState } from "react"

export function ConfigWorkarea() {
  const [f1, setF1] = useState("")
  const [f2, setF2] = useState("")

  return (
    <div>
      <h1>Config Workarea</h1>
      <div className="grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)] gap-1">
        <BasicField type="string" name="String" value={f1} onChange={setF1} showUndo showClear enableClear={false} />
        <BasicField
          changed
          type="integer"
          name="Int"
          value={f2}
          onChange={setF2}
          showUndo
          enableUndo={false}
          showClear
          errors={[
            {
              level: "info",
              message: "This is an info"
            },
            {
              level: "error",
              message: "This is an error 1"
            },
            {
              level: "warning",
              message: "This is a warning"
            },
            {
              level: "error",
              message: "This is an error 2"
            }
          ]}
        />
        <BasicField locked type="string" name="String" value="" onChange={console.log} />
        <BasicField
          locked
          type="string"
          name="String"
          value=""
          onChange={console.log}
          showClear
          enableClear={false}
          showUndo
          enableUndo={false}
        />
      </div>
    </div>
  )
}
