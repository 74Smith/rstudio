/*
 * SessionDetails.tsx
 *
 * Copyright (C) 2021 by RStudio, PBC
 *
 * Unless you have received this program directly from RStudio pursuant
 * to the terms of a commercial license agreement with RStudio, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

import { ISession } from './client/Interface';
import * as React from 'react';

interface ISessionDetailsProps {
   session: ISession;
}

export default class Session extends React.Component <ISessionDetailsProps> {

   public render() {
      const session = this.props.session;
      let suspended = false;

      const status = new Array<string>();
      if (session.running) {
         status.push("Running");
      }
      if (session.executing) {
         status.push("Executing");
      }
      if (status.length === 0) {
         status.push("Suspended");
         suspended = true;
      }

      const renderOpenInRDPLink = session.workbench === "RStudio";

      // pass the sessionURL within the query string by encoding it
      const sessionUrl = encodeURIComponent(session.url);

      return (
         <table className="session-details">
            <tbody>
               <tr>
                  <th>Name</th>
                  <td>{session.display_name}
                  </td>
               </tr>
               { session.job_name ? 
                  <tr>
                     <th>Job Name</th>
                     <td>{session.job_name}</td>
                  </tr>
                  :
                  null
               }
               { session.working_dir ?
                  <tr>
                     <th>Working Dir</th>
                     <td>{session.working_dir}</td>
                  </tr>
                  :
                  null
               }
               { session.r_version ?
                  <tr>
                     <th>R Version</th>
                     <td>R {session.r_version} 
                        {session.r_version_label ? "(" + session.r_version_label + ")" : ""}
                     </td>
                  </tr>
                  :
                  null
               }
               <tr>
                  <th>Status</th>
                  <td>{status.join(", ")}</td>
               </tr>
               { suspended ?
                  <tr>
                     <th>Suspended Size</th>
                     <td>{session.formatted.get("suspend_size")}</td>
                  </tr>
                  :
                  null
               }
               <tr>
                  <th>Created</th>
                  <td>{session.formatted.get("created")}</td>
               </tr>
               { session.formatted.get("last_used") ?
                  <tr>
                     <th>Last Used</th>
                     <td>{session.formatted.get("last_used")}</td>
                  </tr>
                  :
                  null
               }
               { renderOpenInRDPLink ?
                  <tr>
                     <th>
                        <span className="infoIcon glyphicon glyphicon-modal-window"/>
                        <a 
                           href={"download_session/" + 
                          (session.formatted.get("display_name") as string) +
                          ".rdprsp?sessionUrl=" +
                          sessionUrl} 
                           download={(session.formatted.get("display_name") as string) +
                          "_session.rdprsp"}
                        >
                       Open session in RStudio Desktop Pro
                        </a>
                     </th>
                  </tr>
                  :
                  null
               }
            </tbody>
         </table>
      );
   }
}
