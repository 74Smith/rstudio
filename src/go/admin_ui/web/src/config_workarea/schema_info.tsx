import { Button } from "@/components/ui/button"
import { Popover, PopoverContent, PopoverTrigger } from "@/components/ui/popover"
import { FieldSchema, FieldSchemaValue } from "@/lib/api"
import { cn, fieldValueToString } from "@/lib/utils"

import { Info } from "@/icons/info"
import { SaveTo } from "@/icons/save_to"
import { useState } from "react"

export interface SchemaInfoProps {
  schema: FieldSchema
  onSetToDefault?: (value: FieldSchemaValue) => void
}

export function SchemaInfo({ schema, onSetToDefault }: SchemaInfoProps) {
  const [open, setOpen] = useState(false)
  const handleSetToDefault = () => {
    onSetToDefault?.(schema.default)
    setOpen(false)
  }

  const dflt = fieldValueToString(schema.type, schema.default)

  return (
    <Popover modal open={open} onOpenChange={setOpen}>
      <PopoverTrigger asChild>
        <Button variant="fieldControl" size="icon" title="More info" aria-label="More info">
          <Info />
        </Button>
      </PopoverTrigger>
      <PopoverContent className="w-120 p-2">
        <div className="grid grid-cols-2 items-center gap-1">
          <h2 className="font-bold">{schema.name}</h2>
          <pre className="justify-self-end opacity-50">{schema.type}</pre>
          <div>
            Default:{" "}
            <span className={cn(dflt === "Unset" && "opacity-50")}>
              {fieldValueToString(schema.type, schema.default)}
            </span>
          </div>
          <Button
            title="Set field value to default"
            className="justify-self-end"
            variant="ghost"
            size="icon"
            onClick={handleSetToDefault}
          >
            <SaveTo />
          </Button>
          <div className="col-span-full">{schema.description}</div>
        </div>
      </PopoverContent>
    </Popover>
  )
}
