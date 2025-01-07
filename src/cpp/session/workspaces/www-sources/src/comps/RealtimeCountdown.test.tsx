/*
 * RealtimeCountdown.test.tsx
 *
 * Copyright (C) 2024 by Posit Software, PBC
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
import '@testing-library/jest-dom';
import { RealtimeCountdown, RealtimeCountdownProps } from './RealtimeCountdown';

test('smoke test', () => {
  
  // expirationTime is the only required prop
  // should show text
  const output = render(
    <RealtimeCountdown 
      expirationTime={ Date.now() } 
    />
  );

  expect(output.container.querySelector('span')?.textContent).toBeTruthy();

});

describe('thresholds', () => {

  describe('no visible thresholds', () => {
    test('percentage mode', () => {
      const output = render(
        <RealtimeCountdown 
          expirationTime={ Date.now() + 1000 } 
          timeoutLength={ 1000 * 60 }
          thresholds={ [
            {
              percent: 1.0,
              show: false
            }
          ] }
        />
      );
      expect(output.container.querySelector('span')).toBeNull();
    });

    test('absolute mode', () => {
      const output = render(
        <RealtimeCountdown 
          expirationTime={ Date.now() + 1000 } 
          timeoutLength={ 1000 * 60 }
          thresholds={ [
            {
              percent: 1.0,
              abs: 1000,
              show: false
            }
          ] }
        />
      );
      expect(output.container.querySelector('span')).toBeNull();
    });
  });

  describe('visible thresholds', () => {
    test('percentage mode', () => {
      const output = render(
        <RealtimeCountdown 
          expirationTime={ Date.now() + 1000 } 
          timeoutLength={ 1000 * 60 }
          thresholds={ [
            {
              percent: 0.75,
              show: true
            }
          ] }
        />
      );
      expect(output.container.querySelector('span')).not.toBeNull();
    });

    test('absolute mode', () => {
      const output = render(
        <RealtimeCountdown 
          expirationTime={ Date.now() + 1000 } 
          timeoutLength={ 1000 * 60 }
          thresholds={ [
            {
              percent: 1.0,
              abs: 1000,
              show: true
            }
          ] }
        />
      );
      expect(output.container.querySelector('span')).not.toBeNull();
    });
  });

  describe('multiple absolute thresholds', () => {
    const thresholds: RealtimeCountdownProps['thresholds'] = [ {
      percent: 1.0,
      abs: 5 * 60 * 1000,
      show: true,
      props: {
        style: {
          color: 'red'
        }
      }
    },
    {
      percent: 1.0,
      abs: 15 * 60 * 1000,
      show: true,
      props: {
        style: {
          color: 'black'
        }
      }
    } ];

    test.each([
      { 
        title: 'inside thresholds, outside timeout length',
        timeoutLength: 1000 * 60,
        timeLeft: 1000 * 61,
        shown: false
      }, {
        title: 'outside thresholds, outside timeout length',
        timeoutLength: 1000 * 60 * 15,
        timeLeft: 1000 * 60 * 16,
        shown: false
      }, {
        title: 'inside threshold 2, inside timeout length',
        timeLeft: 1000 * 60 * 14,
        shown: true,
        color: 'black'
      }, {
        title: 'inside threshold 1, inside timeout length',
        timeLeft: 1000 * 60 * 4,
        shown: true,
        color: 'red'
      }
    ])('absolute mode: $title', ({ timeoutLength, timeLeft, shown, color }) => {
      const output = render(
        <RealtimeCountdown 
          expirationTime={ Date.now() + timeLeft } 
          timeoutLength={ timeoutLength }
          thresholds={ thresholds }
        />
      );
      if (shown) {
        const span = output.container.querySelector('span');
        expect(span).not.toBeNull();
        if (span && color) {
          expect(span.style.color).toBe(color);
        }
      } else {
        expect(output.container.querySelector('span')).toBeNull();
      }
    });
  });

  describe('multiple percent thresholds', () => {
    const thresholds: RealtimeCountdownProps['thresholds'] = [ {
      percent: 0.25,
      show: true,
      props: {
        style: {
          color: 'red'
        }
      }
    },
    {
      percent: 0.75,
      show: true,
      props: {
        style: {
          color: 'black'
        }
      }
    } ];

    test.each([
      { 
        title: 'inside thresholds, outside timeout length',
        timeoutLength: 1000 * 60,
        timeLeft: 1000 * 61,
        shown: false
      }, {
        title: 'outside thresholds, outside timeout length',
        timeoutLength: 1000 * 60 * 15,
        timeLeft: 1000 * 60 * 16,
        shown: false
      }, {
        title: 'inside threshold 2, inside timeout length',
        timeoutLength: 1000 * 60 * 15,
        timeLeft: 1000 * 60 * 15 * 0.75,
        shown: true,
        color: 'black'
      }, {
        title: 'inside threshold 1, inside timeout length',
        timeoutLength: 1000 * 60 * 15,
        timeLeft: 1000 * 60 * 15 * 0.25,
        shown: true,
        color: 'red'
      }
    ])('percent mode: $title', ({ timeoutLength, timeLeft, shown, color }) => {
      const output = render(
        <RealtimeCountdown 
          expirationTime={ Date.now() + timeLeft } 
          timeoutLength={ timeoutLength }
          thresholds={ thresholds }
        />
      );
      if (shown) {
        const span = output.container.querySelector('span');
        expect(span).not.toBeNull();
        if (span && color) {
          expect(span.style.color).toBe(color);
        }
      } else {
        expect(output.container.querySelector('span')).toBeNull();
      }
    });
  });

});
