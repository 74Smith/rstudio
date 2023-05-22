/*
 * Modal.test.tsx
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
import { fireEvent, render } from '@testing-library/react';
import '@testing-library/jest-dom';
import Modal from './Modal';

test('Show modal with text prompt, and validate onAccept', done => {

  // prompt modal with no children and no checkbox
  const NEW_INPUT_VALUE = 'new input';

  const output = render(
    <Modal
      title="Title"
      contents="this is a test contents"
      prompt="please enter the text here" // displays a text input prompt
      input="default input"
      onDismiss={ (accepted, checked, input) => {
        if (accepted && input === NEW_INPUT_VALUE) {
          done();
        } else {
          done(Error(`accepted was '${accepted}', and input was '${input}'.\n` +
                     `Expected 'true' and '${NEW_INPUT_VALUE}'`));
        }
      } }
      visible={ true }
      acceptText="Confirm"
    />
  );

  expect(output.getByRole('heading')).toHaveTextContent('Title');
  expect(output.getByRole('textbox')).toHaveDisplayValue('default input');
  expect(output.queryByText('please enter the text here')).toBeTruthy();
  expect(output.queryByText('Confirm')).toBeTruthy();

  fireEvent.change(output.getByRole('textbox'), { target: { value: NEW_INPUT_VALUE } });
  fireEvent.keyDown(output.getByRole('textbox'), { key: 'Enter' });

});

test('Show modal with text prompt, and validate onAccept', done => {

  const output = render(
    <Modal
      title="Title"
      contents="this is a test contents"
      checkbox="please check this value"
      onDismiss={ (accepted, checked) => {
        if (accepted && checked) {
          done();
        } else {
          done(Error(`accepted was '${accepted}', and checked was '${checked}'.\n` +
                     'Expected \'true\' and \'true\''));
        }
      } }
      visible={ true }
      acceptText="Confirm"
    />
  );


  expect(output.queryByRole('checkbox')).toBeTruthy();

  fireEvent.click(output.getByRole('checkbox'));
  fireEvent.click(output.getByText('Confirm'));

});

test('Show modal, validate global escape handler', done => {

  render(
    <Modal
      title="Title"
      contents="this is a test contents"
      prompt="please enter the text here" // displays a text input prompt
      input="default input"
      onDismiss={ accepted => {
        if (!accepted) {
          done();
        } else {
          done(Error('accepted should be false when dismissing'));
        }
      } }
      visible={ true }
      acceptText="Confirm"
    />
  );

  fireEvent.keyUp(window, { key: 'Escape', code: 'Escape' });

});
