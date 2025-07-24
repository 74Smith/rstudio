import { Skeleton } from "../ui/skeleton"
import { JupyterLabIcon } from "./jupyter_lab_icon"
import { JupyterNotebookIcon } from "./jupyter_notebook_icon"
import { PositronIcon } from "./positron_icon"
import { RStudioIcon } from "./rstudio_icon"
import { VSCodeIcon } from "./vscode_icon"
import { JupyterLab, JupyterNotebook, Positron, RStudio, VSCode, type Workbench } from "@/lib/workbenches"

export const ProjectLogo = ({ workbench }: { workbench?: Workbench }) => {
  switch (workbench) {
    case JupyterLab:
      return <JupyterLabIcon className="size-5" />
    case JupyterNotebook:
      return <JupyterNotebookIcon className="size-5" />
    case Positron:
      return <PositronIcon className="size-5" />
    case RStudio:
      return <RStudioIcon className="size-5" />
    case VSCode:
      return <VSCodeIcon className="size-5" />
    default:
      return <Skeleton className="size-5 rounded-full" />
  }
}
