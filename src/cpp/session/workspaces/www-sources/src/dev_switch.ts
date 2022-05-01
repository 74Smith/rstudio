import Model from './client/Model';

declare global {
  interface Window { 
    client: Model 
    downloadModel: ()=> void
  }
}

export const DEVELOPMENT = false;
