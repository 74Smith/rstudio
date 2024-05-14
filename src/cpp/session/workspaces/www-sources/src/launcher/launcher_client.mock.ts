import LauncherClient from './launcher_client';
import { InfoResult } from './launcher_model';

LauncherClient.prototype.getInfo = async (): Promise<InfoResult> => {
  return {
    clusters: [],
    result: true,
    version: {
      major: 99,
      minor: 9
    },
    workbenches: {}
  };
};

LauncherClient.prototype.fire = () => { /* do nothing */ };
