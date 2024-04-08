export type Project = {
  name: string
  path: string
}

export const MANAGED_PROJECTS: Project[] = [
  { 
    name: 'Workbench Homepage',
    path: './src/cpp/session/workspaces/www-sources',
  },
  {
    name: 'Workbench JupyterLab',
    path: './src/cpp/session/workspaces/workbench-jupyterlab/extensions'
  },
  {
    name: 'PWB JupyterLab',
    path: './src/cpp/session/workspaces/pwb-jupyterlab/extensions'
  },
  {
    name: 'Launcher UI',
    path: './src/cpp/server/launcher/www-sources'
  },
  {
    name: 'Electron Desktop',
    path: './src/node/desktop'
  },
  {
    name: 'OSX Packaging',
    path: './package/osx/scripts'
  },
  {
    name: 'Quarto Panmirror',
    path: './src/gwt/lib/quarto/'
  },
  {
    name: 'Workbench User Service',
    path: './src/go/user_service'
  },
  {
    name: 'Workbench NSS Module',
    path: './src/rust/user_service_nss'
  }
]
