/*
 * RealtimeCountdown.tsx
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

import React, { useMemo } from 'react';
import { useEffect, useState } from 'react';
import { Show } from './Show';

export interface RealtimeCountdownProps {
  expirationTime: number
  timeoutLength?: number
  thresholds?: { percent: number, abs?: number, props?: React.HTMLAttributes<HTMLElement>, show?: boolean }[]
  onExpire?: () => void
}

const formatTime = (remaining: number) => {

  const seconds = Math.floor(remaining / 1000);
  const minutes = Math.floor(seconds / 60);
  const hours = Math.floor(minutes / 60);

  const pad = (num: number) => num.toString().padStart(2, '0');

  const time = [
    pad(hours % 24),
    pad(minutes % 60),
    pad(seconds % 60)
  ];

  if (!hours) {
    time.shift();
  }

  return time.join(':');
};

export function RealtimeCountdown({
  expirationTime,
  timeoutLength,
  thresholds: propThresholds,
  onExpire,
  children 
}: React.PropsWithChildren<RealtimeCountdownProps>): JSX.Element {

  const [ timeLeft, setTimeLeft ] = useState(expirationTime - Date.now());
  const [ show, setShow ] = useState(!propThresholds?.length);
  const [ displayProps, setDisplayProps ] = useState<React.HTMLAttributes<HTMLElement>>();

  const thresholds = useMemo(() => {
    if (!Array.isArray(propThresholds)) return [];
    return propThresholds;
  }, [ propThresholds ]);

  useEffect(() => {
    let timerId = -1;
    const update = () => {
      window.clearTimeout(timerId);
      let timeLeft = expirationTime - Date.now();

      if (thresholds.length) {
        let reset = true;
        const tl = timeoutLength ?? Number.MAX_SAFE_INTEGER;
        for (const { percent, abs, props, show } of thresholds) {
          const minval = Math.min(percent * tl, abs ? abs : tl);
          if (timeLeft <= minval) {
            setDisplayProps(props);
            setShow(show ?? true);
            reset = false;
            break;
          }
        }
        if (reset) {
          setShow(false);
          setDisplayProps({});
        }
      }

      if (timeLeft <= 0) {
        timeLeft = 0;
        onExpire?.();
      } else {
        timerId = window.setTimeout(update, 1000); 
      }
      setTimeLeft(timeLeft);
    };

    update();

    return () => clearTimeout(timerId);
  }, [ expirationTime, onExpire, timeoutLength, thresholds ]);

  return (
    <Show when={ show }>
      { children }
      <span { ...displayProps }>
        { timeLeft <= 0 ? 'EXPIRING...' : `EXPIRES: ${formatTime(timeLeft)}` }
      </span>
    </Show>
  );

}
