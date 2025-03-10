import { Button } from "@/components/ui/button"
import { Popover, PopoverContent, PopoverTrigger } from "@/components/ui/popover"
import { FieldSchema, FieldSchemaType, FieldSchemaValue } from "@/lib/api"
import { cn } from "@/lib/utils"

import { Info } from "@/icons/info"
import { SaveTo } from "@/icons/save_to"

export interface SchemaInfoProps {
  schema: FieldSchema
  onSetToDefault?: (value: FieldSchemaValue) => void
}

// decorative use only
export function fieldValueToString(type: FieldSchemaType, value: FieldSchemaValue): string {
  if (typeof value === "undefined" || value === null) {
    return "Unset"
  }

  switch (type) {
    case "float": {
      const str = (value as number).toString()
      if (!str.includes(".")) {
        return `${str}.0`
      }
      return str
    }
    case "int":
      return Math.floor(value as number).toString()
    case "boolean":
      return (value as boolean) ? "On" : "Off"
    case "string-list": {
      const result = (value as string[]).join(", ")
      return result ? result : "Unset"
    }
    default:
      return value ? (value as string) : "Unset"
  }
}

export function SchemaInfo({ schema, onSetToDefault }: SchemaInfoProps) {
  const handleSetToDefault = () => {
    onSetToDefault?.(schema.default)
  }

  const dflt = fieldValueToString(schema.type, schema.default)

  return (
    <Popover modal>
      <PopoverTrigger asChild>
        <Button variant="fieldControl" size="icon">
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
