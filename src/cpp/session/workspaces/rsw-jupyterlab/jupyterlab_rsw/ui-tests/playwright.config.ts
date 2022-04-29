import { PlaywrightTestConfig } from '@playwright/test';

const config: PlaywrightTestConfig = {
  timeout: 10000,
  globalSetup: require.resolve('./global-setup'),
  use: {
    // Browser options
    baseURL: 'http://localhost:8888/lab',

    // Context options
    viewport: { width: 1280, height: 720 },

    // Artifacts
    video: 'on',
  },
};

export default config;
