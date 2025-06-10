import jupyterLab from "./jupyterLab.svg"
export function JupyterLabIcon(props: React.HTMLProps<HTMLImageElement>) {
  return <img {...props} src={jupyterLab} role="presentation" />
}

import jupyterNotebook from "./jupyterNotebook.svg"
export function JupyterNotebookIcon(props: React.HTMLProps<HTMLImageElement>) {
  return <img {...props} src={jupyterNotebook} role="presentation" />
}

import rstudio from "./logoRStudioIcon.svg"
export function RStudioProIcon(props: React.HTMLProps<HTMLImageElement>) {
  return <img {...props} src={rstudio} role="presentation" />
}

import positron from "./positron.svg"
export function PositronIcon(props: React.HTMLProps<HTMLImageElement>) {
  return <img {...props} src={positron} role="presentation" />
}

import vscode from "./vsCode.svg"
export function VsCodeIcon(props: React.HTMLProps<HTMLImageElement>) {
  return <img {...props} src={vscode} role="presentation" />
}
