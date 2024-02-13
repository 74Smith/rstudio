/*
 * Project.test.tsx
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

import { IRecentProject } from './client/Interface';
import Formatter from './client/Formatter';
import Project from './Project';

import { render } from '@testing-library/react';
import userEvent from '@testing-library/user-event';
import '@testing-library/jest-dom';

// This is the project-relevant portion of DisplayModel's formatter code.
function formatProject(project: IRecentProject): IRecentProject {
  const pathFont = '12px \'Lucida Sans\', \'DejaVu Sans\', \'Lucida Grande\', ' +
        '\'Segoe UI\', Verdana, Helvetica, sans-serif';
  const formatter = new Formatter();
  const projects: IRecentProject[] = [ project ];
  formatter.apply(projects, 'last_used', formatter.formatTime());
  formatter.apply(projects, 'path', formatter.formatPath(pathFont, 200));
  return projects[0];
}

test('test that missing projects are marked as such in the UI but still navigable', done => {
  const project = formatProject({
    name: 'tempproj',
    display_name: 'tempproj',
    path: '/tmp/tempproj',
    id: 'd5de8d798ead1',
    canonical_path: '/tmp/tempproj',
    not_found: true,
    // @ts-expect-error: Type 'null' is not assignable to type 'number'
    last_used: null,
    owner: 'Me'
  });
  const onNavigate = jest.fn();
  const output = render(<Project project={ project } onNavigate={ onNavigate }/>);

  expect(output.getByText(project.name)).toBeInTheDocument();

  // Missing projects are marked as such in the UI.
  expect(output.getByText('May Have Been Moved or Deleted')).toBeInTheDocument();

  // Missing projects don't have timestamp data, so it ought to be hidden.
  expect(output.queryByText(/^Last Used/)).toBeNull();

  // Users can still try to load potentially-missing projects.
  userEvent.click(output.getByText(project.name));
  expect(onNavigate).toHaveBeenCalled();

  done();
});
