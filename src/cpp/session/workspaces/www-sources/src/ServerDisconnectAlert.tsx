import React, { useEffect, useState } from 'react';

import alert, { dismissAlert } from './Alerts';
import Modal from './comps/Modal';

import HomepageClient, { ServerDisconnectEvent } from './client/HomepageClient';

const title = 'Disconnected from RServer';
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
      title="Disconnected from RServer"
      cancellable
      cancelText="Refresh Now"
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
          onClick={ () => { 
            client.reloadModelNow();
            dismissAlert('server-disconnect'); 
          } }
        >
          Refresh Now
        </button>
      </div>
    ]
  }, 'server-disconnect');

}
