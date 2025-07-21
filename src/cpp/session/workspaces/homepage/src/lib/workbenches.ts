export const JupyterLab = "JupyterLab"
export const JupyterNotebook = "Jupyter Notebook"
export const RStudio = "RStudio" // set to "RStudio" to maintain compatibility
export const VSCode = "VS Code"
export const Positron = "Positron"

export const Workbenches = [JupyterLab, JupyterNotebook, Positron, RStudio, VSCode] as const

export type Workbench = (typeof Workbenches)[number]

export function workbenchName(wb: Workbench) {
  return `${wb}${[Positron, RStudio].includes(wb) ? " Pro" : ""}`
}
