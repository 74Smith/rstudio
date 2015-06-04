/*
 * CollabEditorPro.java
 *
 * Copyright (C) 2009-15 by RStudio, Inc.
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
package org.rstudio.studio.client.workbench.views.source.editors.text;

import org.rstudio.core.client.ExternalJavaScriptLoader;
import org.rstudio.core.client.ExternalJavaScriptLoader.Callback;
import org.rstudio.studio.client.workbench.views.source.editors.text.ace.CollabResources;

import com.google.gwt.core.client.JavaScriptObject;


public class CollabEditorPro extends CollabEditor
{
   @Override
   public void beginCollabSession(final AceEditor editor, 
                                  final String serverUrl)
   {
      firepadLoader_.addCallback(new Callback() 
      {
         @Override
         public void onLoaded()
         {
            filebaseLoader_.addCallback(new Callback()
            {
               @Override
               public void onLoaded()
               {
                  beginLoadedSession(editor, serverUrl);
               }
            });
         }
      });
   }
   
   private void beginLoadedSession(AceEditor editor, String serverUrl)
   {
      // clean out the editor's existing contents
      editor.setText("");
      beginNativeSession(editor.getWidget().getEditor(), serverUrl);
   }
   
   private final native void beginNativeSession(JavaScriptObject aceJSO,
         String serverUrl) /*-{
      // create the filebase connection
      var filebase = new window.Filebase(serverUrl);
      
      // initialize Firepad
      window.Firepad.fromACE(filebase, aceJSO, 
                             { 
                                richTextShortcuts: false, 
                                richTextToolbar: false, 
                                defaultText: '' 
                             });
   }-*/;

   private static final ExternalJavaScriptLoader firepadLoader_ =
         new ExternalJavaScriptLoader(CollabResources.INSTANCE.firepadjs()
               .getSafeUri().asString());
   private static final ExternalJavaScriptLoader filebaseLoader_ =
         new ExternalJavaScriptLoader(CollabResources.INSTANCE.filebasejs()
               .getSafeUri().asString());
}
