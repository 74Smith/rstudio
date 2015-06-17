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

import java.util.HashMap;

import org.rstudio.core.client.ExternalJavaScriptLoader;
import org.rstudio.core.client.ExternalJavaScriptLoader.Callback;
import org.rstudio.studio.client.workbench.views.source.editors.text.ace.Position;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseNative;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseSnapshot;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseValueCallback;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.Firepad;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FirepadResources;
import org.rstudio.studio.client.workbench.views.source.events.CollabEditStartParams;
import org.rstudio.studio.client.workbench.views.source.model.DirtyState;

import com.google.gwt.core.client.GWT;
import com.google.gwt.event.logical.shared.ValueChangeEvent;
import com.google.gwt.event.logical.shared.ValueChangeHandler;
import com.google.gwt.user.client.Command;

public class CollabEditorPro extends CollabEditor
{
   @Override
   public void beginCollabSession(final AceEditor editor, 
                                  final CollabEditStartParams params,
                                  final DirtyState dirtyState,
                                  final Command onComplete)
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
                  beginLoadedSession(editor, params, dirtyState, onComplete);
               }
            });
         }
      });
   }
   
   @Override
   public boolean hasActiveCollabSession(AceEditor editor)
   {
      return firepads_.containsKey(editor);
   }
   
   @Override
   public void endCollabSession(AceEditor editor)
   {
      if (firepads_.containsKey(editor))
      {
         firepads_.get(editor).dispose();
         firepads_.remove(editor);
      }
   }
   
   private void beginLoadedSession(final AceEditor editor, 
         CollabEditStartParams params, final DirtyState dirtyState,
         final Command onComplete)
   {
      // save the cursor position (we're about to lose it)
      final Position cursorPos = editor.getCursorPosition();
      
      // make sure this editor isn't already running a collaborative session
      if (firepads_.containsKey(editor))
      {
         onComplete.execute();
         return;
      }
      
      // create a new Filebase ref to back this session; use our host page URL
      // with the given port
      String url = GWT.getHostPageBaseURL(); 
      if (url.startsWith("https:"))
         url = "wss:" + url.substring(6) + "p/" + params.getUrl() + "/";
      else if (url.startsWith("http:"))
         url = "ws:" + url.substring(5) + "p/" + params.getUrl() + "/";
      else
      {
         // don't try to connect if we can't discover the scheme
         onComplete.execute();
         return;
      }

      final FilebaseNative filebase = FilebaseNative.create(url);
      
      // clean out the editor's existing contents (TODO: this blinks a little
      // more than it should, but Firepad doesn't like starting with content
      // in the editor) -- do this before listening for dirty state changes so
      // we don't get an event for it
      editor.setText("");
      
      // when the server's dirty state changes, write it locally
      filebase.on("/dirty", FilebaseNative.VALUE_EVENT, 
            new FilebaseValueCallback()
      {
         @Override
         public void onValue(FilebaseSnapshot arg)
         {
            dirty_ = arg.getBoolValue();
            if (updatingDirty_)
               return;
            if (arg.getBoolValue())
               dirtyState.markDirty(false);
            else
               dirtyState.markClean();
         }
      });
      
      // create a new firepad (will populate the editor contents from the 
      // initialized filebase) 
      firepads_.put(editor, new Firepad(editor, filebase, params.getUrl(), 
            params.cursorColor(),
            new Command()
      {
         @Override
         public void execute()
         {
            // restore cursor position
            editor.setCursorPosition(cursorPos);
            
            // apply dirty flag from server
            if (dirty_)
               dirtyState.markDirty(false);
            else
               dirtyState.markClean();

            // when our dirty state changes from here out, write it to the
            // collab server
            dirtyState.addValueChangeHandler(new ValueChangeHandler<Boolean>()
            {
               @Override
               public void onValueChange(ValueChangeEvent<Boolean> event)
               {
                  updatingDirty_ = true;
                  filebase.setBool("/dirty", event.getValue(), new Command() 
                  {
                     @Override
                     public void execute()
                     {
                        updatingDirty_ = false;
                     }
                  });
               }
            });
            
            onComplete.execute();
         }
      }));
   }
   
   
   private static final ExternalJavaScriptLoader firepadLoader_ =
         new ExternalJavaScriptLoader(FirepadResources.INSTANCE.firepadjs()
               .getSafeUri().asString());
   private static final ExternalJavaScriptLoader filebaseLoader_ =
         new ExternalJavaScriptLoader(FirepadResources.INSTANCE.filebasejs()
               .getSafeUri().asString());
   
   private HashMap<AceEditor, Firepad> firepads_= 
         new HashMap<AceEditor, Firepad>();
   private boolean updatingDirty_ = false;
   private boolean dirty_ = false;
}
