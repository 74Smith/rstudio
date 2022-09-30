/*
 * selectors.ts
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 */

import { kShinyApp, kQuartoApp } from '../../src/constants';

// Jupyter selectors
export const s_launcherTab = 'div[role="main"] >> text=Launcher';

// RStudio extension selectors
export const s_rsHomeIcon = '#rsw-icon';
export const s_rsProxiedServersHeader = 'header >> text="Proxied Servers"';
export const s_rsSidebarIcon = 'li[data-id="RStudio-Workbench-tab"]';
export const s_rsWidget = '.jp-RStudioWorkbenchWidget';

// Expected proxied server labels
export const s_shinyServer =  "text='resources - " + kShinyApp + "'";
export const s_quartoServer =  "text='resources - " + kQuartoApp + "'";

