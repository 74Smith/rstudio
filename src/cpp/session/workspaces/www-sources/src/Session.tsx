/*
 * Session.tsx
 *
 * Copyright (C) 2009-18 by RStudio, Inc.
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

import * as React from 'react';

interface ISessionProps {
   session: ISession;
   transitioning: boolean;
   onSelection: (selected: boolean) => void;
   onQuit: () => void;
   onNavigate: () => void;
}

interface ISessionState {
   selected: boolean;
}

export default class Session extends React.Component <ISessionProps, ISessionState> {
   private checkbox: React.RefObject<HTMLInputElement>;

   constructor(props: any) {
      super(props);
      this.state = {
         selected: false
      };
      this.checkbox = React.createRef<HTMLInputElement>();
      this.toggleSelect = this.toggleSelect.bind(this);
      this.quit = this.quit.bind(this);
      this.navigate = this.navigate.bind(this);
   }

   public render() {
      const session = this.props.session;
      return (
        <div className="col-md-4 col-xs-6">
          <div className={ "session task " + (session.job_status ? session.job_status : "") + " " +
                          (this.props.transitioning ? "transitioning" : "") + " " +
                          (this.state.selected ? "selected" : "") }
               data-project-id={ session.project_id }>
            <img src="images/session-icon.png" className="task-icon" />
            <input className="task-checkbox" type="checkbox" 
                   name="sessionCheckboxes" 
                   ref={this.checkbox}
                   onClick={this.toggleSelect} />
            <a className="task-quit" onClick={this.quit}
               title="Quit Session">
               <img src="images/quitSession.png" />
            </a>
            <a className="task-header task-path-display" href="#"
               title={session.display_name} 
               onClick={this.navigate}>
             { session.display_name_formatted }
            </a>
            { session.label &&
              ( <a className="task-label" href={ session.launch_url }>{ session.label }</a> )}
            <a className={ "task-info " + (session.label? "" : "no-label") }
               href="#" onClick={this.navigate}>
              <div className="r-version">
                R { session.r_version }
                { session.r_version_label ? "(" + session.r_version_label + ")" : "" }
              </div>
              <div className="task-path-display" title={ session.working_dir }>
                { session.working_dir_formatted }
              </div>
              { session.running && session.executing &&
                  ( <div className="status executing">Executing</div> )}
              { session.running && session.idle &&
                  ( <div className="status idle">Idle</div> )}
              { !session.running && session.pending && 
                  ( <div className="status">Pending</div> )}
              { !session.running && !session.pending &&
                  ( <div className="status suspended">Suspended 
                    { " " + session.last_used_formatted } 
                    { session.suspend_size_formatted ? "; " + session.suspend_size_formatted : "" } 
                    </div> )}
            </a>
          </div>
        </div>
      );
   }

   public navigate() {
      this.props.onNavigate();
   }

   public toggleSelect(e: React.MouseEvent<HTMLInputElement>) {
      this.setState({selected: this.isSelected()});
      this.props.onSelection(this.isSelected());
      return;
   }

   public isSelected(): boolean {
      return this.checkbox.current === null ? false :
         this.checkbox.current.checked;
   }

   public setSelected(selected: boolean) {
      if (this.checkbox.current !== null) {
         this.checkbox.current.checked = selected;
      }
      this.setState({selected: this.isSelected()});
   }

   private quit() {
      this.props.onQuit();
   }
}
