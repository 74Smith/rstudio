import { useMemo } from "react"
import {
  JupyterLab,
  JupyterNotebook,
  VSCode,
  RStudio,
  type Workbench,
  Positron,
  workbenchName
} from "@/lib/workbenches"
import {
  JupyterLabIcon,
  JupyterNotebookIcon,
  PositronIcon,
  RStudioProIcon,
  VsCodeIcon
} from "@/components/icons/workbench_icons"

import { cn } from "@/lib/utils"
import { Tabs, TabsList, TabsTrigger } from "@/components/ui/tabs"

export interface WorkbenchSelectionProps {
  activeWorkbench?: string
  onSelectActiveWorkbench: (workbench: Workbench) => void
  workbenches: Workbench[]
}

export default function WorkbenchSelection({
  activeWorkbench = "",
  onSelectActiveWorkbench,
  workbenches: propWorkbenches
}: WorkbenchSelectionProps) {
  const workbenches = useMemo(() => {
    return propWorkbenches.slice().sort()
  }, [propWorkbenches])

  return (
    <Tabs
      title="Selected Editor"
      aria-label="Selected editor"
      onValueChange={(value) => {
        onSelectActiveWorkbench(value as Workbench)
      }}
      value={activeWorkbench}
    >
      <TabsList className="flex h-max w-full items-center justify-stretch">
        {!workbenches.length ? (
          <div className="col-span-full p-2" key="no-wb-available" tabIndex={0}>
            All types of sessions are disabled in the Posit Workbench configuration. Please contact your system
            administrator for assistance.
          </div>
        ) : (
          workbenches.map((workbench) => {
            const active = activeWorkbench === workbench

            let icon = <PositronIcon className={"h-8"} />
            const title = workbenchName(workbench)
            switch (workbench) {
              case JupyterLab:
                icon = <JupyterLabIcon className={"h-8"} />
                break
              case JupyterNotebook:
                icon = <JupyterNotebookIcon className={"h-8"} />
                break
              case VSCode:
                icon = <VsCodeIcon className={"h-8 rounded-full border border-muted/30"} />
                break
              case RStudio:
                icon = <RStudioProIcon className={"h-8"} />
                break
              case Positron:
                break
            }

            // automatically focus the first element in the list of items
            return (
              <TabsTrigger
                key={workbench}
                value={workbench}
                title={title}
                aria-controls="launcher-ui"
                aria-label={title}
                className={cn("h-12 flex-1", active && "active")}
              >
                {icon}
                <div className="hidden sm:block">{title}</div>
              </TabsTrigger>
            )
          })
        )}
      </TabsList>
    </Tabs>
  )
}
