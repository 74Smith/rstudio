import { INewSession } from './client/Interface';
import alert, { dismissAlert } from './Alerts';

import HomepageClient from './client/HomepageClient';

export function showAutoJoinAlert(client: HomepageClient, newSession: INewSession | null) {
  if (newSession) {
    // jobs have already been sorted, so the first is the most recent and the last is the oldest
    const description = newSession.name ? `"${newSession.name}" will be auto-joined when ready` : 'Session will be auto-joined when ready';
    alert({
      title: 'Auto-joining session', 
      description,
      type: 'info',
      dismissText: 'Cancel Auto-join',
      onDismiss: () => {
        client.setPendingAutoJoin(); 
      }
    }, 'auto-join-session');
  } else {
    dismissAlert('auto-join-session');
  }
}
