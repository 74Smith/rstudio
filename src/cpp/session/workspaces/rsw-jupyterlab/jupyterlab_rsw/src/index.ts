import { JupyterFrontEnd, JupyterFrontEndPlugin } from '@jupyterlab/application';
import { ICommandPalette } from '@jupyterlab/apputils';
import { LabIcon } from '@jupyterlab/ui-components';
import { Panel, Widget } from '@lumino/widgets';

import rstudioHome from '../images/rstudio.svg';
import rstudioPanel from '../images/rstudio_panel.svg';
import { requestAPI } from './handler';
import { RStudioWorkbenchWidget } from './widget';

const rstudioIcon = new LabIcon({
  name: 'jupyterlab_rsw:home-icon',
  svgstr: rstudioHome,
});

const rstudioPanelIcon = new LabIcon({
  name: 'jupyterlab_rsw:panel-icon',
  svgstr: rstudioPanel,
});

function returnHome(): void {
  location.assign('/home');
}

function registerCommands(app: JupyterFrontEnd, palette: ICommandPalette): void {
  // Register command to return to RStudio Workbench home
  const command = 'jupyterlab_rsw:return-home';
  app.commands.addCommand(command, {
    label: 'Return to RStudio Workbench Home',
    caption: 'Return to RStudio Workbench Home',
    execute: returnHome
  });
  palette.addItem({ command, category: 'RStudio Workbench' });
}

function addRStudioIcon(app: JupyterFrontEnd): void {
  // Add RStudio icon that return the user to home to menu bar
  const rstudio_widget = new Widget();
  rstudio_widget.id = 'rsw-icon';
  rstudio_widget.node.onclick = returnHome;

  rstudioIcon.element({
    container: rstudio_widget.node,
    justify: 'center',
    margin: '2px 5px 2px 5px',
    height: 'auto',
    width: '20px',
  });
  app.shell.add(rstudio_widget, 'top', { rank: 1 });
}

async function getEnvVariables() {
  try {
    const data = await requestAPI<any>('envvars');
    console.log('received data: ' + data);
    console.log('type: ' + typeof data);
  } catch (reason) {
    console.error(`Error on GET /jupyterlab-rsw/envvars. \n${reason}`);
  }
}

async function getServers() {
  try {
    const data = await requestAPI<any>('servers');
    console.log('received servers: ' + data);
    console.log('type: ' + typeof data);
  } catch (reason) {
    console.error(`Error on GET /jupyterlab-rsw/servers. \n${reason}`);
  }
}

function addSideBar(app: JupyterFrontEnd) {
  const panel = new Panel();
  panel.id = 'RStudio-Workbench-tab';
  panel.title.icon = rstudioPanelIcon;
  getEnvVariables();
  getServers()
  panel.addWidget(new RStudioWorkbenchWidget());
  app.shell.add(panel, 'left', { rank: 501 });
}

async function activate(app: JupyterFrontEnd, palette: ICommandPalette) {
  registerCommands(app, palette);
  addRStudioIcon(app);
  addSideBar(app);
}

/**
 * Initialization data for the jupyterlab_rsw extension.
 */
const plugin: JupyterFrontEndPlugin<void> = {
  id: 'jupyterlab-rsw',
  autoStart: true,
  requires: [ICommandPalette],
  activate: activate,
};

export default plugin;
