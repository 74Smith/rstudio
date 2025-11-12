/*
 * index.tsx
 *
 * Copyright (C) 2022 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import React from 'react';
import ReactDOM from 'react-dom';
import AppRoute from './AppRoute';
import { setCurrentTheme } from './comps/ThemeControl';

// IE-friendly CSS link loading to allow for serverless theming
// This is currently just hardcoded for default and high-contrast
// for accessiblity but we could easily extend this out for other themes.
// This works as the browser will choose the style of the last included
// CSS so by appending this to the end of the <head> element it takes
// priority.

const theme = window.localStorage.getItem('theme');

if (theme) {
  setCurrentTheme(theme || 'default');
} else {
  // if no stored preference can be found, query the media for dark-mode preference
  setCurrentTheme(
    window.matchMedia('(prefers-color-scheme: dark)').matches ? 'darkMode' : 'default',
    true,
  );
}

ReactDOM.render(<AppRoute />, document.getElementById('app') as HTMLElement);

// Determine if user should see legacy homepage based on preference hierarchy:
// 1. Explicit user choice (localStorage) - highest priority
// 2. Admin default (useLegacyHomepage server setting)
// 3. System default (new homepage)

function shouldUseLegacyHomepage(): boolean {
  // Check for explicit user choice first
  const userChoice = localStorage.getItem('use-legacy-homepage');
  if (userChoice !== null) {
    return userChoice === 'true';
  }

  // Check admin default (this will be set by the server when useLegacyHomepage=true)
  // For now, we'll add a placeholder - this should be replaced with actual server data
  // @ts-ignore - accessing global window property that may be set by server
  const adminUseLegacyHomepage = document.querySelector('meta[name="admin_use_legacy_homepage"]')?.getAttribute('content');
  return adminUseLegacyHomepage === 'true';
}

if (!shouldUseLegacyHomepage()) {
  const url = new URL(window.location.href);
  const match = /(\/)(n)(\/[a-zA-Z0-9]{21}\/workspaces\/)/.exec(window.location.pathname);
  if (match && match.length === 4) {
    url.pathname =
      window.location.pathname.slice(0, match.index) + match[1] + 's' + match[3];
    window.location.href = url.toString()
  }
}
