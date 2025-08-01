import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "../ui/tooltip"
import { ProjectLogo } from "../icons/project_logo"
import { cn } from "@/lib/utils"
import { Positron, VSCode, type Workbench } from "@/lib/workbenches"

export function ProjectNameCell({ name, workbenches }: { name?: string; workbenches: Workbench[] }) {
  // TODO: Add JupyterLab back once we have proper project support for it
  const showWorkbenches = Array.from(new Set<Workbench>([...workbenches, /*JupyterLab,*/ Positron, VSCode]))

  return workbenches.length < 1 ? (
    <span className={cn("whitespace-nowrap", !!name && "opacity-50")}>{name ?? "(no project)"}</span>
  ) : (
    <TooltipProvider>
      <Tooltip delayDuration={700}>
        <TooltipTrigger>
          <span className="whitespace-nowrap">{name}</span>
        </TooltipTrigger>
        <TooltipContent>
          <div className="relative z-10 flex items-center gap-3 p-1">
            {showWorkbenches.map((workbench) => (
              <div
                key={workbench}
                className={cn("size-max rounded-full outline outline-primary-foreground drop-shadow-md/20")}
              >
                <ProjectLogo workbench={workbench} />
              </div>
            ))}
          </div>
        </TooltipContent>
      </Tooltip>
    </TooltipProvider>
  )
}
