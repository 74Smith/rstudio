import React, { useMemo } from 'react';
import { useEffect, useState } from 'react';
import { Show } from './Show';

export interface RealtimeCountdownProps {
  expirationTime: number
  timeout?: number
  thresholds?: { percent: number, abs?: number, props: React.HTMLAttributes<HTMLElement>, show: boolean }[]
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
  timeout,
  thresholds: propThresholds,
  onExpire,
  children 
}: React.PropsWithChildren<RealtimeCountdownProps>): JSX.Element {

  const [ timeLeft, setTimeLeft ] = useState(expirationTime - Date.now());
  const [ show, setShow ] = useState(false);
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

      if (typeof timeout === 'number' && 
          thresholds.length) {
        let reset = true;
        for (const { percent, abs, props, show } of thresholds) {
          const minval = Math.min(percent * timeout, abs ? abs : timeout);
          if (timeLeft <= minval) {
            setDisplayProps(props);
            setShow(show);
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
  }, [ expirationTime, onExpire, timeout, thresholds ]);

  return (
    <Show when={ show }>
      { children }
      <span { ...displayProps }>
        { timeLeft <= 0 ? 'EXPIRING...' : `EXPIRES: ${formatTime(timeLeft)}` }
      </span>
    </Show>
  );

}
