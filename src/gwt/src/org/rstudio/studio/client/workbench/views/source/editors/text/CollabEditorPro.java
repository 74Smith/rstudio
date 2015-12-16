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

import java.util.ArrayList;

import org.rstudio.core.client.ExternalJavaScriptLoader;
import org.rstudio.core.client.ExternalJavaScriptLoader.Callback;
import org.rstudio.core.client.StringUtil;
import org.rstudio.core.client.files.FileSystemItem;
import org.rstudio.core.client.js.JsObject;
import org.rstudio.core.client.widget.Operation;
import org.rstudio.studio.client.application.events.EventBus;
import org.rstudio.studio.client.common.GlobalDisplay;
import org.rstudio.studio.client.projects.SharedProject;
import org.rstudio.studio.client.projects.events.FollowProjectUserEvent;
import org.rstudio.studio.client.projects.events.SyncProjectUserCursorEvent;
import org.rstudio.studio.client.projects.model.ProjectUser;
import org.rstudio.studio.client.server.ServerError;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.server.VoidServerRequestCallback;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.views.files.model.FilesServerOperations;
import org.rstudio.studio.client.workbench.views.source.SourceWindowManager;
import org.rstudio.studio.client.workbench.views.source.editors.text.ace.Position;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseNative;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseSnapshot;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FilebaseValueCallback;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.Firepad;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FirepadResources;
import org.rstudio.studio.client.workbench.views.source.editors.text.firepad.FirepadSyncedCallback;
import org.rstudio.studio.client.workbench.views.source.events.CollabEditEndedEvent;
import org.rstudio.studio.client.workbench.views.source.events.CollabEditSavedEvent;
import org.rstudio.studio.client.workbench.views.source.events.CollabEditStartParams;
import org.rstudio.studio.client.workbench.views.source.events.CollabExternalEditEvent;
import org.rstudio.studio.client.workbench.views.source.model.DirtyState;
import org.rstudio.studio.client.workbench.views.source.model.SourceDocument;
import org.rstudio.studio.client.workbench.views.source.model.SourceServerOperations;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.event.logical.shared.ValueChangeEvent;
import com.google.gwt.event.logical.shared.ValueChangeHandler;
import com.google.gwt.event.shared.HandlerRegistration;
import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.Timer;
import com.google.inject.Inject;
import com.google.inject.Provider;

public class CollabEditorPro extends CollabEditor
                             implements FollowProjectUserEvent.Handler,
                                        SyncProjectUserCursorEvent.Handler,
                                        CollabEditSavedEvent.Handler,
                                        CollabExternalEditEvent.Handler,
                                        FirepadSyncedCallback
{
   @Inject
   public CollabEditorPro(EventBus events, 
                          Provider<SharedProject> pSharedProject,
                          Provider<SourceServerOperations> pServer,
                          Provider<FilesServerOperations> pFilesServer,
                          Provider<Session> pSession,
                          Provider<EventBus> pEvents,
                          Provider<GlobalDisplay> pGlobalDisplay,
                          Provider<SourceWindowManager> pSourceWinMgr)
   {
      pSharedProject_ = pSharedProject;
      pSession_ = pSession;
      pServer_ = pServer;
      pEvents_ = pEvents;
      pGlobalDisplay_ = pGlobalDisplay;
      pFilesServer_ = pFilesServer;
      pSourceWinMgr_ = pSourceWinMgr;
      
      events.addHandler(FollowProjectUserEvent.TYPE, this);
      events.addHandler(SyncProjectUserCursorEvent.TYPE, this);
      events.addHandler(CollabEditSavedEvent.TYPE, this);
      events.addHandler(CollabExternalEditEvent.TYPE, this);
   }

   @Override
   public void beginCollabSession(final AceEditor editor, 
                                  final CollabEditStartParams params,
                                  final DirtyState dirtyState,
                                  final Command onComplete)
   {
      dirtyState_ = dirtyState;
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
                  beginLoadedSession(editor, params, onComplete);
               }
            });
         }
      });
   }
   
   @Override
   public boolean hasActiveCollabSession(AceEditor editor)
   {
      return editor_ == editor;
   }
   
   @Override
   public boolean hasFollowingCollabSession(AceEditor editor)
   {
      if (editor_ != editor)
         return false;
      
      return followUser_ != null;
   }
   
   @Override
   public void endCollabSession(AceEditor editor)
   {
      if (editor_ == editor)
      {
         boolean hadFocus = editor_ == null ? false : editor_.isFocused();

         // clean up local resources
         if (firepad_ != null)
            firepad_.dispose();
         firepad_ = null;

         // firepad disposal can blur the editor, so restore focus now
         if (hadFocus)
            editor_.setFocus(true);
         
         editor_ = null;

         // clean up dirty state listener
         if (dirtyState_ != null)
         {
            if (dirtyReg_ != null)
            {
               dirtyReg_.removeHandler();
               dirtyReg_ = null;
            }
            dirtyState_ = null;
         }

         // let server know this collab session has ended (the connection exists
         // solely between the client browser and the collab session)
         if (params_ != null)
         {
            pSharedProject_.get().reportCollabDisconnected(params_.getPath(), 
                  params_.getId());
         }
      }
   }

   // Event handlers ----------------------------------------------------------

   @Override
   public void onFollowProjectUser(FollowProjectUserEvent event)
   {
      if (firepad_ != null)
      {
         followUser(event.getUser(), firepad_.getFilebase());
      }
   }
   
   @Override
   public void onSyncProjectUserCursor(SyncProjectUserCursorEvent event)
   {
      if (firepad_ != null && params_ != null &&
          event.getPath() == params_.getPath())
      {
         syncUserCursor(event.getUser(), firepad_.getFilebase(), false);
         
         // pop this cursor from shared project state
         pSharedProject_.get().popCursorSync(params_.getPath());
      }
   }

   @Override
   public void onCollabEditSaved(CollabEditSavedEvent event)
   {
      // ensure we have a firepad bound to document this event belongs to
      if (firepad_ == null || params_ == null ||
          event.getData().getId() != params_.getId())
         return;
      
      // write the hash contents into the collaborative session
      FilebaseNative filebase = firepad_.getFilebase();
      filebase.setString("/crc32", event.getData().getCrc32(), null);
   }

   @Override
   public void onCollabExternalEdit(CollabExternalEditEvent event)
   {
      if (firepad_ == null || params_ == null ||
          event.getDocId() != params_.getId())
         return;

      // prevent re-entrancy
      if (handlingExternalEdit_)
         return;
      
      handlingExternalEdit_ = true;
      
      // extract the CRC32 from the filebase 
      final FilebaseNative filebase = firepad_.getFilebase();
      filebase.once("/crc32", FilebaseNative.VALUE_EVENT, 
            new FilebaseValueCallback()
      {
         @Override
         public void onValue(final FilebaseSnapshot val)
         {
            // if the hash is cleared then some other user is dealing with this
            if (val.getStringValue() == "")
            {
               handlingExternalEdit_ = false;
               return;
            }
            
            // if not we need to--clear the hash and prompt the user
            filebase.setString("/crc32", "", new Command()
            {
               @Override
               public void execute()
               {
                  promptExternalEdit(val.getStringValue());
               }
            });
         }
      });
   }

   @Override
   public void onSynced(boolean isSynced)
   {
      if (isSynced && cleanAfterSync_ != null)
      {
         // clear dirty state and restore crc32
         if (dirtyState_.getValue())
         {
            pServer_.get().setSourceDocumentDirty(
                  params_.getId(), 
                  false, new VoidServerRequestCallback());
         }
         dirtyState_.markClean();
         handlingExternalEdit_ = false;
         firepad_.getFilebase().setString("/crc32", cleanAfterSync_, null);
         cleanAfterSync_ = null;
      }
   }

   // Private methods ---------------------------------------------------------
   
   private void promptExternalEdit(final String crc32)
   {
      // if not dirty, we can just load the new contents without prompting
      if (!dirtyState_.getValue())
      {
         revertDocument(crc32);
         return;
      }

      // if dirty, we need to prompt to load new changes into the session
      pGlobalDisplay_.get().showYesNoMessage(
            GlobalDisplay.MSG_WARNING,
            "File Changed",
            "The file " + FileSystemItem.getNameFromPath(params_.getPath()) + 
            " has changed on disk. Do you want to reload the file from " +
            "disk? All unsaved changes made by you or other users editing " +
            "this file will be discarded.",
            false,
            new Operation()
            {
               public void execute()
               {
                  revertDocument(crc32);
               }
            },
            new Operation()
            {
               public void execute()
               {
                  // ignore this and make sure everyone else does too
                  pServer_.get().ignoreExternalEdit(params_.getId(), 
                        new VoidServerRequestCallback());
                  firepad_.getFilebase().setString("/crc32", crc32, null);
                  handlingExternalEdit_ = false;
               }
            },
            null,
            "Reload and Discard",
            "Ignore",
            true);
   }
   
   private void revertDocument(final String crc32)
   {
      // read encoding from local knowledge of source documents
      String encoding = "UTF-8";
      JsArray<SourceDocument> docs = pSourceWinMgr_.get().getSourceDocs();
      for (int i = 0; i < docs.length(); i++)
      {
         if (docs.get(i).getId() == params_.getId())
         {
            encoding = docs.get(i).getEncoding();
         }
      }

      // get file contents from server 
      pFilesServer_.get().getFileContents(params_.getPath(), encoding, 
            new ServerRequestCallback<String>()
            {
               @Override
               public void onResponseReceived(String response)
               {
                  // replace contents of firepad
                  firepad_.getFirepad().setText(response);
                  
                  // finish up when sync completes
                  cleanAfterSync_ = crc32;
               }

               @Override
               public void onError(ServerError error)
               {
                  pGlobalDisplay_.get().showErrorMessage("Cannot Revert", 
                        "The file " + params_.getPath() + " could not be " +
                        "read.");
                  handlingExternalEdit_ = false;
                  firepad_.getFilebase().setString("/crc32", crc32, null);
               }
            });
   }

   private void followUser(ProjectUser user, FilebaseNative filebase)
   {
      // remove any previous registration
      if (followRegistration_ != null && followUser_ != null)
      {
         filebase.off("/users/" + followUser_.getClientId() + "/cursor", 
               FilebaseNative.VALUE_EVENT, followRegistration_);
         followRegistration_ = null;
      }
      followUser_ = null;

      // expected -- happens when we unfollow without following someone new
      if (user == null)
         return;

      // begin synchronizing the user's cursor
      followRegistration_ = syncUserCursor(user, filebase, true);
      followUser_ = user;
   }
   
   private void beginLoadedSession(final AceEditor editor, 
         final CollabEditStartParams params, final Command onComplete)
   {
      // make sure this editor isn't already running a collaborative session
      if (editor_ != null)
      {
         onComplete.execute();
         return;
      }
      
      final boolean hadFocus = editor.isFocused();
      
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
      
      // supply the host node if given
      if (!StringUtil.isNullOrEmpty(params.getHostNode()))
         url += "?host_node=" + params.getHostNode();

      final FilebaseNative filebase = FilebaseNative.create(url);
      
      // when the server's dirty state changes, write it locally
      filebase.on("/dirty", FilebaseNative.VALUE_EVENT, 
            new FilebaseValueCallback()
      {
         @Override
         public void onValue(FilebaseSnapshot arg)
         {
            dirty_ = arg.getBoolValue();
            if (updatingDirty_ || arg.getBoolValue() == dirtyState_.getValue())
               return;

            // write the dirty flag locally (the server synchronizes it 
            // automatically when it receives a save notification from another
            // session)
            updatingDirty_ = true;
            if (arg.getBoolValue())
            {
               dirtyState_.markDirty(false);
            }
            else
            {
               // we need to notify the server so it doesn't continue to think
               // the document's dirty when another user's saved it
               if (dirtyState_.getValue())
               {
                  pServer_.get().setSourceDocumentDirty(params.getId(), false,
                        new VoidServerRequestCallback());
               }
               dirtyState_.markClean();
            }
            updatingDirty_ = false;
         }
      });
      
      filebase.onClosed(new Command() 
      {
         @Override
         public void execute()
         {
            // create the event 
            CollabEditEndedEvent evt = new CollabEditEndedEvent(
               CollabEditEndedEvent.Data.create(params_.getPath()));

            // broadcast event to this window
            pEvents_.get().fireEvent(evt);

            // broadcast to main window too (if applicable)
            if (!SourceWindowManager.isMainSourceWindow())
            {
               pEvents_.get().fireEventToMainWindow(evt);
            }
         }
      });
      
      // if we're following a user, begin synching their cursor immediately
      if (pSharedProject_.get().getFollowingUser() != null)
      {
         followUser(pSharedProject_.get().getFollowingUser(), filebase);
      }
         
      // if we're doing a one-time cursor sync, queue it
      ProjectUser syncCursorUser = pSharedProject_.get().popCursorSync(
            params.getPath());
      if (syncCursorUser != null)
      {
         syncUserCursor(syncCursorUser, filebase, false);
      }

      // create a new firepad (will populate the editor contents from the 
      // initialized filebase) 
      firepad_ = new Firepad(editor, filebase, params.cursorColor(),
            new Command()
      {
         @Override
         public void execute()
         {
            // apply dirty flag from server
            if (dirty_)
               dirtyState_.markDirty(false);
            else
               dirtyState_.markClean();

            // when our dirty state changes from here out, write it to the
            // collab server
            dirtyReg_ = dirtyState_.addValueChangeHandler(
               new ValueChangeHandler<Boolean>()
            {
               @Override
               public void onValueChange(ValueChangeEvent<Boolean> event)
               {
                  if (updatingDirty_)
                     return;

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
            
            // focus the editor if it was previously focused (firepad's content
            // swapping can cause it to lose focus)
            if (hadFocus)
            {
               editor.focus();
            }
            
            // turn off drag support during the collaborative editing session 
            // (note that we do not restore it afterwards because, even after
            // disconnection, firepad manages to leave the editor in a state in
            // which trying to drag text causes a hang; see case 5095)
            editor.getWidget().getEditor().setDragEnabled(false);

            // write our own cursor immediately (firepad waits until the cursor
            // is focused and moved, but we want to be able to bring it into
            // view at the beginning of the session)
            JsObject cursor = JsObject.createJsObject();
            int cursorStart = editor.getSession().getDocument().positionToIndex(
                  editor.getSelectionStart(), 0);
            int cursorEnd = editor.getSession().getDocument().positionToIndex(
                  editor.getSelectionEnd(), 0);
            cursor.setInteger("position", cursorStart);
            cursor.setInteger("selectionEnd", cursorEnd);
            filebase.setJSO("/users/" + 
               pSession_.get().getSessionInfo().getClientId() + "/cursor",
               cursor, null);
            
            firepad_.getFirepad().onSynced(CollabEditorPro.this);
            
            onComplete.execute();
         }
      });
      
      // record bound editor and collab session params
      editor_ = editor;
      params_ = params;
   }
   
   private JavaScriptObject syncUserCursor(final ProjectUser user, 
         final FilebaseNative filebase, final boolean follow)
   {
      final String path = "/users/" + user.getClientId() + "/cursor";
      final ArrayList<FilebaseValueCallback> callbacks = 
            new ArrayList<FilebaseValueCallback>();
      callbacks.add(new FilebaseValueCallback()
      {
         @Override
         public void onValue(FilebaseSnapshot val)
         {
            // if no cursor is available but we're trying to do a one-time sync,
            // wait a few ms for the cursor to become available and try again
            if (val.getJSOValue() == null && !follow)
            {
               retries_--;
               if (retries_ > 0)
               {
                  new Timer() {
                     @Override
                     public void run()
                     {
                        filebase.once(path, FilebaseNative.VALUE_EVENT, 
                              callbacks.get(0));
                     }
                  }.schedule(250);
               }
            }
            ensureCursorVisible(val, !follow);
         }
         
         private int retries_ = 8;
      });
      if (follow)
         return filebase.on(path, FilebaseNative.VALUE_EVENT, 
               callbacks.get(0));
      else
         return filebase.once(path, FilebaseNative.VALUE_EVENT, 
               callbacks.get(0));
   }
   
   private void ensureCursorVisible(FilebaseSnapshot cursorVal, boolean center)
   {
      if (editor_ == null)
         return;

      // extract the endpoint of the other user's selection 
      JsObject cursor = cursorVal.getJsObjValue();
      if (cursor == null)
         return;
      Integer idx = cursor.getInteger("selectionEnd");
      if (idx == null)
         return;
      
      // convert to a local position and ensure it's visible
      Position pos = editor_.getSession().getDocument().indexToPosition(idx, 0);
      if (pos == null)
         return;

      // we only do row-based visibility checks right now, so check only on
      // row entry/exit
      if (lastRow_ != pos.getRow())
      {
         // ensure that the row isn't hidden behind a fold
         editor_.unfold(pos.getRow());

         // ensure that the row isn't offscreen
         if (!editor_.isPositionVisible(pos)) 
         {
            // consider: do we need to do horizontal scrolling too? 
            editor_.scrollToLine(pos.getRow(), center);
         }

         // cache last row considered
         lastRow_  = pos.getRow();
      }
   }
   
   
   private static final ExternalJavaScriptLoader firepadLoader_ =
         new ExternalJavaScriptLoader(FirepadResources.INSTANCE.firepadjs()
               .getSafeUri().asString());
   private static final ExternalJavaScriptLoader filebaseLoader_ =
         new ExternalJavaScriptLoader(FirepadResources.INSTANCE.filebasejs()
               .getSafeUri().asString());
   
   private final Provider<SharedProject> pSharedProject_;
   private final Provider<Session> pSession_;
   private final Provider<SourceServerOperations> pServer_;
   private final Provider<FilesServerOperations> pFilesServer_;
   private final Provider<EventBus> pEvents_;
   private final Provider<GlobalDisplay> pGlobalDisplay_;
   private final Provider<SourceWindowManager> pSourceWinMgr_;
   
   private Firepad firepad_ = null;
   private AceEditor editor_ = null;
   private boolean updatingDirty_ = false;
   private boolean dirty_ = false;
   private boolean handlingExternalEdit_ = false;
   private String cleanAfterSync_ = null;
   private DirtyState dirtyState_;
   private CollabEditStartParams params_;
   private int lastRow_ = 0;
   private HandlerRegistration dirtyReg_;

   private JavaScriptObject followRegistration_;
   private ProjectUser followUser_;
}
