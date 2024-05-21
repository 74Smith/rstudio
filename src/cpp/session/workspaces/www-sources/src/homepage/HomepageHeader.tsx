import React, { useCallback } from 'react';
import { IModel } from '../client/Interface';
import WorkbenchIcon from '../comps/WorkbenchIcon';
import ThemeControl from '../comps/ThemeControl';
import { DEVELOPMENT } from '../dev_switch';
import HomepageClient from '../client/HomepageClient';

export interface HomepageHeaderProps {
  model: IModel
  client: HomepageClient
}

export function HomepageHeader(props: HomepageHeaderProps): JSX.Element {
  const { model, client } = props;

  const csrf = useCallback((el: HTMLInputElement) => {
    if (!el) { return; }

    el.value = client.getCsrfToken();
  }, [ client ]);

  return (
    <div id="rStudioHeader" role="banner">
      <div className="band">
        <div className="innards bandContent">
          <WorkbenchIcon/>
          <div id="rightSideContainer">
            <div className="flexCenter">
              { !DEVELOPMENT ? null : 
                <a onClick={ () => { client.downloadModelContents(); } }>DEVELOPMENT</a>
              }
              <div id="currentUser">
                <div className="user">
                  <div className="userName">{ model.userDisplayName ?? model.username }</div>
                </div>
              </div>

              <div className="menu">
                <div className="menuItems">
                  <div className="menuItem">
                    <form method="post" action="../../../auth-sign-out">
                      <input type="hidden" name="rs-csrf-token" ref={ csrf } />
                      <input
                        id="signOutBtn"
                        className="menuItem"
                        type="submit"
                        value="Sign Out"
                      />
                    </form>
                  </div>
                  <div className="menuItem">
                    <ThemeControl />
                  </div>
                </div>
              </div>
            </div>
          </div>
        </div>
      </div>
    </div>
  );
}
