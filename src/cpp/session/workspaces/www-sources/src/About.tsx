/*
 * About.tsx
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

import * as React from 'react';

/**
 * Component for the About section of the page (static links, etc.)
 */
export default class About extends React.Component {
   public render() {
      return (
         <div className="content-box">
            <img className="header-image" src="images/help-large.png" />
            <h3>About</h3>
            <div className="row help-content">
               <div className="col-lg-6 col-md-12 col-xs-12">
                  <h4 className="help-header">
                     <img src="images/r-2x.png" /> R Resources
                  </h4>
                  <ul className="list-unstyled">
                     <li><a rel="noreferrer" href="https://www.rstudio.org/links/r-online-learning" target="_blank">Learning R Online</a></li>
                     <li><a rel="noreferrer" href="https://cran.rstudio.com/web/views/" target="_blank">CRAN Task Views</a></li>
                     <li><a rel="noreferrer" href="https://stackoverflow.com/questions/tagged/r" target="_blank">R on StackOverflow</a></li>
                     <li><a rel="noreferrer" href="https://www.rstudio.org/links/help-with-r" target="_blank">Getting Help with R</a></li>
                  </ul>
               </div>
               <div className="col-lg-6 col-md-12 col-xs-12">
                  <h4 className="help-header">
                     <img src="images/rstudio-2x.png" /> RStudio
                  </h4>
                  <ul className="list-unstyled">
                     <li><a rel="noreferrer" href="https://www.rstudio.org/links/rstudio-support" target="_blank">RStudio IDE Support</a></li>
                     <li><a rel="noreferrer" href="https://www.rstudio.org/links/cheat_sheets" target="_blank">RStudio Cheat Sheets</a></li>
                     <li><a rel="noreferrer" href="https://twitter.com/rstudiotips" target="_blank">RStudio Tip of the Day</a></li>
                     <li><a rel="noreferrer" href="https://www.rstudio.org/links/rstudio-r-packages" target="_blank">RStudio Packages</a></li>
                     <li><a rel="noreferrer" href="https://www.rstudio.org/links/rstudio-products" target="_blank">RStudio Products</a></li>
                  </ul>
               </div>
            </div>
         </div>) 
   }
}
