import React, { useContext, useEffect, useMemo, useState } from 'react';
import { LauncherContext } from './LauncherProvider';
import { Positron, RStudio, Workbenches } from '../client/Workbenches';
import { Show } from '../comps/Show';

export function WorkbenchError({ children }: { children?: React.ReactNode }) {
  const launcherClient = useContext(LauncherContext);

  const [ workbench, setWorkbench ] = useState(launcherClient.workbench);
  const [ showLangError, setShowLangError ] = useState(false);
  const [ showSslError, setShowSslError ] = useState(false);

  const lang = useMemo(() => {
    const workbenchInfo = launcherClient.info?.workbenches[workbench];
    if (!workbenchInfo) { return ''; }

    return workbenchInfo.lang?.name;
  }, [ launcherClient, workbench ]);

  const showError = useMemo(() => {
    return (showLangError || showSslError) && workbench;
  }, [ showLangError, showSslError, workbench ]);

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
    if ([ RStudio, Positron ].includes(sessionName)) {
      sessionName += ' Pro';
    }
    return sessionName;
  }, [ workbench ]);

  useEffect(() => {
    const onSetWorkbench = (workbench: typeof Workbenches[number]) => {
      setWorkbench(workbench);
    };

    const onCanStart = (canStart: boolean) => {
      if (canStart) {
        setShowLangError(false);
        setShowSslError(false);
        return;
      }

      if (launcherClient.sessionPrereqs.lang) {
        setShowLangError(false);
      } else {
        setShowLangError(true);
      }

      if (launcherClient.sessionPrereqs.allowInsecure) {
        setShowSslError(false);
      } else {
        setShowSslError(true);
      }

    };

    launcherClient.on('set-workbench', onSetWorkbench);
    launcherClient.on('can-start', onCanStart);

    return () => {
      launcherClient.off('set-workbench', onSetWorkbench);
      launcherClient.off('can-start', onCanStart);
    };

  }, [ launcherClient ]);

  return !showError ? <>{ children }</> : (
    <div id="launcher-lang-error" style={ { color: 'var(--red)', marginTop: '0.5em' } }>
      <Show when={ showLangError }>
        <p style={ { marginTop: '0.5em' } }>
          { sessionName } Sessions cannot be started because a necessary dependency is not installed: { lang }.
          Please contact your system administrator for assistance.
        </p>
        <p style={ { marginTop: '1em' } }>
          More details about installing { lang } can be found <a href={ url } rel="noreferrer" target="_blank">here</a>.
        </p>
      </Show>
      <Show when={ showSslError }>
        <Show when={ showLangError }>
          <hr style={ { marginTop: '1em' } } />
        </Show>
        <p style={ { marginTop: '0.5em' } }>
          { sessionName } Sessions require a secure (SSL-enabled) web environment in order to start and run properly.
        </p>
        <p style={ { marginTop: '1em' } }>
          More details about enabling SSL for Workbench can be found <a 
            href={ 'https://docs.posit.co/ide/server-pro/hardening/set_up_ssl.html' } 
            rel="noreferrer" 
            target="_blank"
          >here</a>.
        </p>
      </Show>
    </div>
  );
}
