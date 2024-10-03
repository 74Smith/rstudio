/*
 * WorkbenchSelection.test.tsx
 *
 * Copyright (C) 2023 by Posit Software, PBC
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
import WorkbenchSelection from './WorkbenchSelection';
import { Workbenches } from '../client/Workbenches';

beforeAll(() => {
  window.isSecureContext = true;
});

test('Verify that keyboard controls work properly', async () => {

  const activeWorkbench = { workbench: '' };
  const workbenches = Workbenches.slice().sort();

  const output = render(
    <WorkbenchSelection
      onSelectActiveWorkbench={ workbench => { activeWorkbench.workbench = workbench; } }
      workbenches={ workbenches }
    />
  );

  const verifyActive = (element: Element, active = true) => {
    expect(element.getAttribute('aria-controls')).toBeDefined();
    expect(element.getAttribute('aria-selected')).toBe(active ? 'true' : 'false');
    expect(element.getAttribute('data-active')).toBe(active ? 'true' : 'false');
  };

  const verifyTabStates = (index: number) => {
    for (let i = 0; i < Workbenches.length; i++) {
      verifyActive(tabList.children[i], i === index);
    }
  };

  // WorkbenchSelection has no selection by default
  const tabList = output.queryByRole('tablist') as HTMLElement;
  verifyTabStates(-1);
  expect(activeWorkbench.workbench).toBe('');
  
  // test that keyboard controls work. Active element dispatches keyup event to tablist
  // End key
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'End', code: 'End' });
  verifyTabStates(4);
  expect(activeWorkbench.workbench).toBe(workbenches[4]);

  // Home key
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'Home', code: 'Home' });
  verifyTabStates(0);
  expect(activeWorkbench.workbench).toBe(workbenches[0]);

  // tab panel wraps at beginning
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowLeft', code: 'ArrowLeft' });
  verifyTabStates(4);
  expect(activeWorkbench.workbench).toBe(workbenches[4]);

  // the tab panel wraps at end
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowRight', code: 'ArrowRight' });
  verifyTabStates(0);
  expect(activeWorkbench.workbench).toBe(workbenches[0]);

  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowRight', code: 'ArrowRight' });
  verifyTabStates(1);
  expect(activeWorkbench.workbench).toBe(workbenches[1]);

  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowRight', code: 'ArrowRight' });
  verifyTabStates(2);
  expect(activeWorkbench.workbench).toBe(workbenches[2]);

  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'ArrowLeft', code: 'ArrowLeft' });
  verifyTabStates(1);
  expect(activeWorkbench.workbench).toBe(workbenches[1]);

  // Other random keys don't make any changes
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'A', code: 'KeyA' });
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'B', code: 'KeyB' });
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'C', code: 'KeyC' });
  fireEvent.keyUp(document.activeElement as HTMLElement, { key: 'D', code: 'KeyD' });
  verifyTabStates(1);
  expect(activeWorkbench.workbench).toBe(workbenches[1]);

});
