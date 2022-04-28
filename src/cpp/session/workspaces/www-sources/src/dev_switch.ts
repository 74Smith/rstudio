import HomepageClient from './client/HomepageClient';

declare global {
  interface Window { 
    client: HomepageClient 
    downloadModel: ()=> void
  }
}

export const DEVELOPMENT = false;
