import { useState } from "react"
import { Field } from "./field"
import { FieldSchemaValue } from "@/lib/api"

export function ConfigWorkarea() {
  const [f1, setF1] = useState<FieldSchemaValue>("")
  const [f2, setF2] = useState<FieldSchemaValue>("")
  const [f3, setF3] = useState<FieldSchemaValue>()
  const [f4, setF4] = useState<FieldSchemaValue>([])

  return (
    <div>
      <h1>Config Workarea</h1>
      <div className="grid grid-cols-[repeat(3,_max-content)_1fr_repeat(2,_max-content)] gap-1">
        <Field
          schema={{
            default: "",
            description: "This is a string",
            name: "String",
            type: "string",
            locked: false
          }}
          value={{
            version: "1",
            value: f1
          }}
          onChange={setF1}
        />
        <Field
          schema={{
            default: "",
            description: "This is an integer",
            name: "Integer",
            type: "int",
            locked: false
          }}
          value={{
            version: "1",
            value: f2
          }}
          onChange={setF2}
        />
        <Field
          schema={{
            default: "",
            description: "This is a boolean",
            name: "Boolean",
            type: "boolean",
            locked: false
          }}
          value={{
            version: "1",
            value: f3
          }}
          onChange={setF3}
        />
        <Field
          schema={{
            default: "",
            description: "This is a boolean",
            name: "String List",
            type: "string-list",
            locked: false
          }}
          value={{
            version: "1",
            value: f4
          }}
          onChange={setF4}
        />
      </div>
    </div>
  )
}
