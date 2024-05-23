import React, { useContext, useEffect, useState } from 'react';
import { LauncherContext } from './LauncherProvider';
import { Show } from '../comps/Show';

export interface QueueSelectionProps {
  queue?: string
  defaultQueue?: string
  queues: string[]
  disabled?: boolean
}

export function QueueSelection({
  queue: propQueue,
  queues: propQueues,
  defaultQueue,
  disabled
}: QueueSelectionProps) {

  const id = 'rstudio_label_queue';

  const launcherClient = useContext(LauncherContext);

  const [ queue, setQueue ] = useState(propQueue || defaultQueue);
  const [ queues, setQueues ] = useState(propQueues);

  useEffect(() => {
    setQueue(propQueue);
  }, [ propQueue ]);

  useEffect(() => {
    if (!defaultQueue) {
      setQueues(propQueues);
      return;
    }

    // move (default) up to the first in the list
    const queues = [ ...propQueues ];
    const indexOf = queues.indexOf(defaultQueue);
    if (indexOf === -1) { return; } 
    queues.splice(indexOf, 1);
    queues.unshift(defaultQueue);
    setQueues(queues);
  }, [ propQueues, defaultQueue ]);

  const onInput = (evt: React.ChangeEvent<HTMLSelectElement>) => {
    launcherClient.updateLaunchSpec({ queues: [ evt.currentTarget.value ] });
  };

  return (
    <>
      <label htmlFor={ id }>Queue</label> 
      <Show 
        when={ queues.length && !disabled }
        fallback={ 
          <select disabled id={ id } className="input disabled" value={ queue }>
            <option value={ queue }>{ queue }</option>
          </select>
        }
      >
        <div className="flex center">
          <select
            id={ id }
            value={ queue }
            onInput={ onInput }
            style={ { flex: 1 } }
          >
            {
              queues.map(queue => 
                <option key={ queue } value={ queue }>
                  { queue + `${queue === defaultQueue ? ' (default)' : ''}` }
                </option>
              )
            }
          </select>
        </div>
      </Show>
    </>
  );
}
