import type { Column, Table } from "@tanstack/react-table"
import { Columns3CogIcon } from "lucide-react"
import { Button } from "../ui/button"
import { Checkbox } from "../ui/checkbox"
import { Popover, PopoverContent, PopoverTrigger } from "../ui/popover"

// eslint-disable-next-line @typescript-eslint/no-explicit-any
export function ColumnVisibilityPopover({ table }: { table: Table<any> }) {
  // create a set of groups from the columnGroup meta
  const groups = new Map<string, Column<unknown>[]>()

  for (const col of table.getAllColumns()) {
    if (!col.getCanHide()) {
      continue
    }
    const groupName = col.columnDef.meta?.columnGroup ?? "Details"
    const cols = groups.get(groupName) ?? []
    // only show columns that have the option to be hidden
    cols.push(col)
    groups.set(groupName, cols)
  }

  return (
    <Popover>
      <PopoverTrigger asChild>
        <Button variant={"invisible"} size={"icon"} title="Column settings" aria-label="Column settings">
          <Columns3CogIcon />
        </Button>
      </PopoverTrigger>
      <PopoverContent className="w-max">
        <div className="flex flex-col">
          {Array.from(groups.entries()).map(([groupName, cols], index) => (
            <>
              {index > 0 && <hr className="my-2" />}
              <h3>
                <strong>{groupName}</strong>
              </h3>
              {cols.map((column) => (
                <label key={column.id} className="flex items-center gap-1">
                  <Checkbox
                    checked={column.getIsVisible()}
                    disabled={!column.getCanHide()}
                    onClick={column.getToggleVisibilityHandler()}
                  />
                  {column.columnDef.header?.toString() ?? ""}
                </label>
              ))}
            </>
          ))}
        </div>
      </PopoverContent>
    </Popover>
  )
}
