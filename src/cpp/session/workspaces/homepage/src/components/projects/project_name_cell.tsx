import { FolderXIcon } from "lucide-react"
import { Tooltip, TooltipContent, TooltipProvider, TooltipTrigger } from "../ui/tooltip"
import { ProjectLogo } from "../icons/project_logo"
import { cn } from "@/lib/utils"
import { Positron, type Workbench } from "@/lib/workbenches"

export function ProjectNameCell({
  name,
  workbenches = [],
  notFound,
  position = "middle"
}: {
  name?: string
  workbenches?: Workbench[]
  notFound?: boolean
  position: "first" | "last" | "only" | "middle"
}) {
  if (!name) {
    return <span className="opacity-70 select-none">(no project)</span>
  }

  if (position === "middle" || position === "last") {
    return null
  }

  if (workbenches.length >= 1 || notFound) {
    return (
      <TooltipProvider>
        <Tooltip>
          <TooltipTrigger
            data-row-position={position}
            className={cn(
              "flex min-h-9 items-center gap-2",
              (!!notFound || !name) && "opacity-70",
              "high-c:opacity-100"
            )}
          >
            {notFound && <FolderXIcon className="size-5" />}
            <span className="whitespace-nowrap">{name}</span>
          </TooltipTrigger>
          <TooltipContent>
            <div className="relative z-10 flex items-center gap-3 p-1">
              {notFound ? (
                <div>Project could not be located in storage</div>
              ) : (
                workbenches.map((workbench) => (
                  <div
                    key={workbench}
                    className={cn(
                      "size-max outline outline-primary-foreground drop-shadow-md/20",
                      workbench === Positron ? "rounded-sm" : "rounded-full"
                    )}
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

  return <span>{name}</span>
}
