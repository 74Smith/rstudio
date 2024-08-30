/*
 * Published.tsx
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
import { IPublishRecord } from './client/Interface';
import { Show } from './comps/Show';

interface IPublishedProps {
   kind: string
   record: IPublishRecord
   onNavigate?: () => void
}

export default class Published extends React.Component<IPublishedProps> {
  constructor(props: IPublishedProps) {
    super(props);
  }

  public render() {
    const record = this.props.record;
    const truncName = record.name.slice(0, 40);

    const enabled = !!this.props.onNavigate;

    const handleOnNavigate = (evt: React.MouseEvent<HTMLDivElement>) => {
      if (!enabled) return;
      evt.stopPropagation();
      this.props.onNavigate!();
    };

    const handleOnView = (evt: React.MouseEvent<HTMLButtonElement>) => {
      evt.stopPropagation();
      window.open(record.url, '_blank');
    };

    return (
      <div 
        role="listitem" 
        aria-label={ record.name } 
        className={ `listItem ${enabled ? 'navigable' : ''}` }
        onClick={ handleOnNavigate }
      >
        <div className="itemDetails">
          <div className="itemHeader">
            { enabled ?
              <a className="itemTitleSmall" href="#">{ truncName }</a>
              :
              <span className="itemTitleSmall">{ truncName }</span>
            }
          </div>
          <Show when={ record.url }>
            <button 
              onClick={ handleOnView }
              className="btn btn-default"
            >
              View&nbsp;
              <i className="bi bi-box-arrow-up-right"/>
            </button>
          </Show>
        </div>
      </div>
    );
  }
}
