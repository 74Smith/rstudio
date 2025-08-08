import { FolderXIcon } from "lucide-react"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "../ui/tooltip"
import { ProjectLogo } from "../icons/project_logo"
import { cn } from "@/lib/utils"
import { Positron, VSCode, type Workbench } from "@/lib/workbenches"

export function ProjectNameCell({
  name,
  workbenches,
  notFound
}: {
  name?: string
  workbenches: Workbench[]
  notFound?: boolean
}) {
  // TODO: Add JupyterLab back once we have proper project support for it
  const showWorkbenches = Array.from(new Set<Workbench>([...workbenches, /*JupyterLab,*/ Positron, VSCode]))

  return workbenches.length < 1 && !notFound ? (
    <span className={cn("whitespace-nowrap", !name && "opacity-70", "high-c:opacity-100")}>
      {name ?? "(no project)"}
    </span>
  ) : (
    <TooltipProvider>
      <Tooltip>
        <TooltipTrigger
          className={cn("flex min-h-9 items-center gap-2", notFound && "opacity-70", "high-c:opacity-100")}
        >
          {notFound && <FolderXIcon className="size-5" />}
          <span className="whitespace-nowrap">{name}</span>
        </TooltipTrigger>
        <TooltipContent>
          <div className="relative z-10 flex items-center gap-3 p-1">
            {notFound ? (
              <div>Project could not be located in storage</div>
            ) : (
              showWorkbenches.map((workbench) => (
                <div
                  key={workbench}
                  className={cn("size-max rounded-full outline outline-primary-foreground drop-shadow-md/20")}
                >
                  <ProjectLogo workbench={workbench} />
                </div>
              ))
            )}
          </div>
        </TooltipContent>
      </Tooltip>
    </TooltipProvider>
  )
}
