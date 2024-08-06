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

  const handleSignOut = async () => {
    if (!localStorage.getItem('clearVSCodeData')) {
      localStorage.removeItem('vscodeDataLoaded');
      try {
        const databases = (await indexedDB.databases()).filter(db => db.name && db.name.startsWith('vscode-web'));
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
