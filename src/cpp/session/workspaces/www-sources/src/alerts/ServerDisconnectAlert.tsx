import React, { useEffect, useState } from 'react';

import alert, { dismissAlert } from './Alerts';
import Modal from '../comps/Modal';

import HomepageClient from '../client/HomepageClient';
import { ServerDisconnectEvent } from '../client/Events';

const title = 'Disconnected from Workbench';
const description = 'The server cannot be reached. Attempting to reconnect...';
  
export function ServerDisconnectModal({ client }: { client: HomepageClient }): JSX.Element {

  const [ visible, setVisible ] = useState(false);

  useEffect(() => {
    const onServerDisconnect = (evt: Event) => {
      const severe = (evt as ServerDisconnectEvent).severe;
      setVisible(severe);
    };

    const onServerReconnect = () => {
      setVisible(false);
    };

    client.addEventListener('server-disconnect',  onServerDisconnect);
    client.addEventListener('load-model', onServerReconnect);

    return () => {
      client.removeEventListener('server-disconnect',  onServerDisconnect);
      client.removeEventListener('load-model',  onServerReconnect);
    };

  }, [ client ]);

  useEffect(() => {
    const app = document.getElementById('app');
    if (app) {
      app.style.filter = visible ? 'blur(6px)' : '';
    }
  }, [ visible ]);

  return (
    <Modal
      title="Disconnected from Workbench"
      cancellable
      cancelText="Retry Now"
      visible={ visible }
      onDismiss={ accepted => { 
        if (!accepted) { client.reloadModelNow(); }
        else { setVisible(false); }
      } }
    >
      <div>{ description }</div>
    </Modal>
  );
}

export function showServerDisconnectAlert(client: HomepageClient, severe = false) {
  if (severe) { 
    dismissAlert('server-disconnect');
    return; 
  }

  alert({
    title,
    description,
    type: 'error',
    actions: [
      <div key="reload">
        <button 
          className="btn btn-default"
          onClick={ evt => { 
            // put visual feedback here, even though it's
            // not directly connected with the refresh itself
            evt.currentTarget.animate([ 
              { opacity: 0.5, pointerEvents: 'none', offset: 0.05 }, 
              { opacity: 0.5, pointerEvents: 'none', offset: 0.9 },
              { opacity: 1.0 }
            ], { duration: 2000, fill: 'none' });
            client.reloadModelNow();
          } }
        >
          Retry Now
        </button>
      </div>
    ]
  }, 'server-disconnect');

}
