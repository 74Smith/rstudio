/*
 * Status.test.ts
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

import { createJob, createSession } from './DataFactories';
import { ISession } from './Interface';
import { actionAllowed, sessionStatus } from './Status';
import { RStudio } from './Workbenches';

const R_WORKBENCH = RStudio;
const NON_R_WORKBENCH = 'Anything Else';

// this default session is not running and not executing
const defaultSession = createSession();
defaultSession.workbench = NON_R_WORKBENCH;

// the default job is finished
const defaultJob = createJob(); 

test('Session displays pending status description correctly', () => {

  // must be RStudio Pro workbench
  // this isn't really a possible state, but it should still display properly
  // with two pending jobs in the description
  const session: ISession = {
    ...defaultSession,
    activity_state: 'pending',
    workbench: R_WORKBENCH,
    suspend_size: 10_000,
    jobs: [ 
      { ...defaultJob, status: 'Pending' },
      { ...defaultJob, status: 'Pending' } 
    ]
  };

  const { name, description, interactionEnabled } = sessionStatus(session);
  // only applies to running sessions
  expect(name).toBe('pending');
  expect(description.endsWith('2 processes are in a pending state.')).toBe(true);
  expect(interactionEnabled).toBe(true);

});

test('Already-suspended session cannot be set to suspending by a user action', () => {
  const session = createSession();
  session.activity_state = 'suspended';

  expect(actionAllowed('suspend', session)).toBe(false);
});
