/*
 * TabPanel.test.tsx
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
import { render } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import '@testing-library/jest-dom';
import TabPanel, { Tab } from './TabPanel';

test('Show tab panel with one tab', () => {

  const output = render(
    <TabPanel
    >
      <Tab
        title="Details"
      >
        <div>This is where the details are</div>
      </Tab>
    </TabPanel>
  );

  expect(output.queryByRole('tablist')?.childElementCount).toBeGreaterThan(0);

  // check that that the tab's id is present so that the 
  // aria labelled-by attribute can work properly
  const tab = output.queryByRole('tab');
  expect(tab).toBeTruthy();
  expect(tab?.id).toBe('tabpanel-details-0');

  const tabPanel = output.queryByRole('tabpanel');
  expect(tabPanel).toBeTruthy();

  // check that the aria labelled-by is there
  expect(tabPanel?.getAttribute('aria-labelledby')).toBe('tabpanel-details-0');

});

test('Show tab panel with more than one tab', () => {

  const titles = [ 'Details', 'Jobs' ];

  const output = render(
    <TabPanel
    >
      <Tab
        title={ titles[0] }
      >
        <div>This is where the details are</div>
      </Tab>
      <Tab
        title={ titles[1] }
      >
        <div>This is where the jobs are</div>
      </Tab>
    </TabPanel>
  );

  expect(output.queryByRole('tablist')?.childElementCount).toBeGreaterThan(1);

  const tabs = output.queryAllByRole('tab');
  expect(tabs.length).toBe(2);

  // check that all the ids are correct
  for (let i = 0; i < tabs.length; i++) {
    const tab = tabs[i];
    expect(tab.id).toBe(`tabpanel-${titles[i].toLowerCase()}-${i}`);
  }

  const tabPanels = output.queryAllByRole('tabpanel');
  expect(tabPanels.length).toBe(2);

  // check that the aria labelled-by is there
  // check that all the ids are correct
  for (let i = 0; i < tabPanels.length; i++) {
    const tabPanel = tabPanels[i];
    expect(tabPanel?.getAttribute('aria-labelledby'))
      .toBe(`tabpanel-${titles[i].toLowerCase()}-${i}`);
  }

  // verify that the child has been placed correctly in the correct tab
  expect(tabPanels[1].firstChild?.textContent).toBe('This is where the jobs are');

  // check that focus changes to the next tab from the default (1st) one
  userEvent.tab();
  expect(tabs[1]).toEqual(document.activeElement);

  // tab back to the first element
  userEvent.tab({ shift: true });
  expect(tabs[0]).toEqual(document.activeElement);

});
