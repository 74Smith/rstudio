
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

  const clearIndexedDBsWithPrefix = async (prefix: string) => {
    try {
      const databases = (await indexedDB.databases()).filter(db => db.name && db.name.startsWith(prefix));
      for (const db of databases) {
        if (db.name) { // redundant check to satisfy TypeScript
          const request = indexedDB.open(db.name);
          request.onsuccess = function(event) {
            const db = request.result;
            const objectStoreNames = db.objectStoreNames;
            for (let i = 0; i < objectStoreNames.length; i++) {
              const storeName = objectStoreNames[i];
              const objectStore = db.transaction([storeName], 'readwrite').objectStore(storeName);
              objectStore.clear();
            }
          }
          request.onerror = function(event) {
            console.error('Error clearing IndexedDB: ', event);
          }
        }
      }
    } catch (error) {
      console.error('Error accessing IndexedDB: ', error);
    }
  }

  const handleSignOut = async () => {
    if (localStorage.getItem('clear-vscode-db-on-logout') === 'true') {
      localStorage.removeItem('vscodeDataLoaded');
      clearIndexedDBsWithPrefix('vscode-web');
    }
    if (localStorage.getItem('clear-positron-db-on-logout') === 'true') {
      localStorage.removeItem('positronDataLoaded');
      clearIndexedDBsWithPrefix('positron-web');
    }
  }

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
              <a
                style={ { marginRight: '1rem' } }
                href="#"
                onClick={ () => {
                  window.localStorage.setItem('use-legacy-homepage', 'false');
                  window.location.reload();
                } }
              >
                Switch to new homepage
              </a>
              <div id="currentUser">
                <div className="user">
                  <div className="userName">{ model.userDisplayName ?? model.username }</div>
                </div>
              </div>

              <div className="menu">
                <div className="menuItems">
                  <div className="menuItem">
                    <form method="post" action="../../../auth-sign-out" onSubmit={handleSignOut}>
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
