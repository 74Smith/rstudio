import { JupyterFrontEnd, JupyterFrontEndPlugin } from '@jupyterlab/application';
import { ICommandPalette } from '@jupyterlab/apputils';
import { LabIcon } from '@jupyterlab/ui-components';
import { Widget } from '@lumino/widgets';
import rstudioHome from '../images/rstudio.svg';

const rstudioIcon = new LabIcon({
  name: 'jupyterlab_rsw:home-icon',
  svgstr: rstudioHome,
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

function activate(app: JupyterFrontEnd, palette: ICommandPalette): void {
  console.log('JupyterLab RSW extension is activated!');
  registerCommands(app, palette);
  addRStudioIcon(app);
}

/**
 * Initialization data for the jupyterlab_rsw extension.
 */
const plugin: JupyterFrontEndPlugin<void> = {
  id: 'jupyterlab_rsw',
  autoStart: true,
  requires: [ICommandPalette],
  activate: activate,
};

export default plugin;
