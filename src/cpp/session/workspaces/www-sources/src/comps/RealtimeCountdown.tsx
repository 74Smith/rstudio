import React from 'react';
import { useEffect, useState } from 'react';

export interface RealtimeCountdownProps {
  expirationTime: number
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

  return `${time[0]}:${time[1]}:${time[2]}`;
};

export function RealtimeCountdown({
  expirationTime,
  onExpire
}: RealtimeCountdownProps): JSX.Element {

  const [ timeLeft, setTimeLeft ] = useState(expirationTime - Date.now());

  useEffect(() => {
    let timerId = -1;
    const update = () => {
      window.clearTimeout(timerId);
      let timeLeft = expirationTime - Date.now();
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
  }, [ expirationTime, onExpire ]);

  return (
    <span>
      { timeLeft <= 0 ? 'Expired' : formatTime(timeLeft) }
    </span>
  );

}
