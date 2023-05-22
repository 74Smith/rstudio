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
import { render, fireEvent } from '@testing-library/react';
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
  expect(tab?.id).toBe('tab-details-0');

  const tabPanel = output.queryByRole('tabpanel');
  expect(tabPanel).toBeTruthy();

  // check that the aria labelled-by is there
  expect(tabPanel?.getAttribute('aria-labelledby')).toBe('tab-details-0');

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
    expect(tab.id).toBe(`tab-${titles[i].toLowerCase()}-${i}`);
  }

  const tabPanels = output.queryAllByRole('tabpanel');
  expect(tabPanels.length).toBe(2);

  // check that the aria labelled-by is there
  // check that all the ids are correct
  for (let i = 0; i < tabPanels.length; i++) {
    const tabPanel = tabPanels[i];
    expect(tabPanel?.getAttribute('aria-labelledby'))
      .toBe(`tab-${titles[i].toLowerCase()}-${i}`);
  }

  // verify that the child has been placed correctly in the correct tab
  expect(tabPanels[1].firstChild?.textContent).toBe('This is where the jobs are');

});

test('Verify that keyboard controls work properly', async () => {

  const titles = [ 'Details', 'Jobs', 'Furthermore' ];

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
      <Tab
        title={ titles[2] }
      >
        <div>This is where furthermores are</div>
      </Tab>
    </TabPanel>
  );

  const tabPanels = output.queryAllByRole('tabpanel');
  expect(tabPanels[1].firstChild?.textContent).toBe('This is where the jobs are');

  const verifyActive = (element: Element, active = true) => {
    expect(element.getAttribute('aria-controls')).toBeDefined();
    expect(element.getAttribute('aria-selected')).toBe(active ? 'true' : 'false');
    expect(element.getAttribute('data-active')).toBe(active ? 'true' : 'false');
  };

  const verifyTabStates = (index: number) => {
    for (let i = 0; i < titles.length; i++) {
      verifyActive(tabList.children[i], i === index);
    }
  };

  // check that the first tab is focused by default when the tabpanel is shown
  const tabList = output.queryByRole('tablist') as HTMLElement;
  expect(tabList.firstChild).toBe(document.activeElement);
  verifyTabStates(0);
  
  // test that keyboard controls work. Active element dispatches keyup event to tablist
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowRight', code: 'ArrowRight' });
  verifyTabStates(1);

  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowRight', code: 'ArrowRight' });
  verifyTabStates(2);

  // the tab panel wraps at end
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowRight', code: 'ArrowRight' });
  verifyTabStates(0);

  // tab panel wraps at beginning
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowLeft', code: 'ArrowLeft' });
  verifyTabStates(2);

  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowLeft', code: 'ArrowLeft' });
  verifyTabStates(1);

  // Home key
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'Home', code: 'Home' });
  verifyTabStates(0);

  // End key
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'End', code: 'End' });
  verifyTabStates(2);

  // Other random keys don't make any changes
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'A', code: 'KeyA' });
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'B', code: 'KeyB' });
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'C', code: 'KeyC' });
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'D', code: 'KeyD' });
  verifyTabStates(2);

});
