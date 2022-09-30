/*
 * playwright.config.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 */

import { PlaywrightTestConfig } from '@playwright/test';

const config: PlaywrightTestConfig = {
  timeout: 60_000,
  retries: 3,
  globalSetup: require.resolve('./global-setup'),
  workers: undefined,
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
