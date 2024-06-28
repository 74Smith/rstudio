import React, { useContext, useEffect, useMemo, useState } from 'react';
import { LauncherContext } from './LauncherProvider';
import { RStudio, Workbenches } from '../client/Workbenches';

export function LangError({ children }: { children?: React.ReactNode }) {
  const launcherClient = useContext(LauncherContext);

  const [ workbench, setWorkbench ] = useState(launcherClient.workbench);
  const [ showLangError, setShowLangError ] = useState(false);

  const lang = useMemo(() => {
    const workbenchInfo = launcherClient.info?.workbenches[workbench];
    if (!workbenchInfo) { return ''; }

    return workbenchInfo.lang?.name;
  }, [ launcherClient, workbench ]);

  const url = useMemo(() => {
    if (!lang) { return ''; }

    switch (lang) {
    case ('Jupyter'):
      return 'https://docs.posit.co/ide/server-pro/integration/jupyter-standalone.html';
    case 'R':
      return 'https://docs.posit.co/resources/install-r/';
    case 'code-server':
      return 'https://docs.posit.co/ide/server-pro/vscode_sessions/installation.html';
    default: 
      return 'https://docs.posit.co/ide/server-pro';
    }
  }, [ lang ]);

  const sessionName = useMemo(() => {
    let sessionName = workbench;
    if (sessionName === RStudio) {
      sessionName += ' Pro';
    }
    return sessionName;
  }, [ workbench ]);

  useEffect(() => {
    const onSetWorkbench = (workbench: typeof Workbenches[number]) => {
      setWorkbench(workbench);
    };

    const onCanStart = (canStart: boolean) => {
      if (canStart || launcherClient.sessionPrereqs.lang) {
        setShowLangError(false);
        return;
      }

      setShowLangError(true);
      return;
    };

    launcherClient.on('set-workbench', onSetWorkbench);
    launcherClient.on('can-start', onCanStart);

    return () => {
      launcherClient.off('set-workbench', onSetWorkbench);
      launcherClient.off('can-start', onCanStart);
    };

  }, [ launcherClient ]);

  return !(showLangError && workbench) ? <>{ children }</> : (
    <div id="launcher-lang-error" style={ { color: 'var(--red)', marginTop: '0.5em' } }>
      <p style={ { marginTop: '0.5em' } }>
        { sessionName } Sessions cannot be started because a necessary dependency is not installed: { lang }.
        Please contact your system administrator for assistance.
      </p>
      <p style={ { marginTop: '1em' } }>
        More details about installing { lang } can be found <a href={ url } rel="noreferrer" target="_blank">here</a>.
      </p>
    </div>
  );
}
