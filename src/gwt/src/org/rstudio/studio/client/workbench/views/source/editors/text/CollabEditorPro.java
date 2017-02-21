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

import org.rstudio.core.client.Debug;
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
import org.rstudio.studio.client.workbench.views.source.events.SaveFailedEvent;
import org.rstudio.studio.client.workbench.views.source.events.SaveInitiatedEvent;
import org.rstudio.studio.client.workbench.views.source.model.DirtyState;
import org.rstudio.studio.client.workbench.views.source.model.SourceDocument;
import org.rstudio.studio.client.workbench.views.source.model.SourceServerOperations;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JavaScriptObject;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.JsArrayString;
import com.google.gwt.user.client.Command;
import com.google.gwt.user.client.Timer;
import com.google.inject.Inject;
import com.google.inject.Provider;

public class CollabEditorPro extends CollabEditor
                             implements FollowProjectUserEvent.Handler,
                                        SyncProjectUserCursorEvent.Handler,
                                        CollabEditSavedEvent.Handler,
                                        CollabExternalEditEvent.Handler,
                                        FirepadSyncedCallback,
                                        SaveInitiatedEvent.Handler,
                                        SaveFailedEvent.Handler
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
      events.addHandler(SaveInitiatedEvent.TYPE, this);
      events.addHandler(SaveFailedEvent.TYPE, this);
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
      if (editor_ != editor)
      {
         return;
      }
      
      try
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

         dirtyState_ = null;

         // forget all revisions from this session
         savedRevision_ = null;
         currentRevision_ = null;
         localSavedRevision_ = null;
         remoteSavingRevision_ = null;

         // let server know this collab session has ended (the connection exists
         // solely between the client browser and the collab session)
         if (params_ != null)
         {
            pSharedProject_.get().reportCollabDisconnected(params_.getPath(), 
                  params_.getId());
         }
      }
      catch(Exception e)
      {
         // this runs in the tab close path, so eat exceptions (with logging)
         Debug.logException(e);
      }
   }

   // Event handlers ----------------------------------------------------------

   @Override
   public void onFollowProjectUser(FollowProjectUserEvent event)
   {
      if (firepad_ != null)
      {
         followUser(event.getUser(), filebase_);
      }
   }
   
   @Override
   public void onSyncProjectUserCursor(SyncProjectUserCursorEvent event)
   {
      if (firepad_ != null && params_ != null &&
          event.getPath() == params_.getPath())
      {
         syncUserCursor(event.getUser(), filebase_, false);
         
         // pop this cursor from shared project state
         pSharedProject_.get().popCursorSync(params_.getPath());
      }
   }

   @Override
   public void onCollabEditSaved(CollabEditSavedEvent event)
   {
      // ensure we have a firepad bound to document this event belongs to
      if (firepad_ == null || params_ == null ||
          event.getData().getId() != params_.getId() ||
          localSavedRevision_ == null)
         return;
      
      // write the hash contents into the collaborative session
      filebase_.setString("/crc32", event.getData().getCrc32(), null);
      
      // move the local revision into the saved revision
      filebase_.setString("/saved_revision", localSavedRevision_, null);
      filebase_.setString("/saving_revision", "", null);
      
      // move the write times
      filebase_.setDouble("/current_write_time", event.getData().getWriteTime(), 
            null);
      filebase_.setDouble("/previous_write_time", currentWriteTime_, null);
      
      // cancel the disconnect guards now that we've successfully saved
      filebase_.cancelDisconnectOps("/saved_revision");
      filebase_.cancelDisconnectOps("/saving_revision");
      
      // clear local saved revision
      localSavedRevision_ = null;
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
      
      // check to be sure this write time doesn't correspond to a known,
      // recently saved revision (this can happen when the server detects stale
      // write times due to NFS caching)
      double lastWriteTime = Math.floor(event.getLastModified() / 1000);
      if (lastWriteTime == currentWriteTime_ ||
          lastWriteTime == previousWriteTime_)
      {
         return;
      }
      
      // if some other user has initiated a save but hasn't finished it, ignore
      // this change
      if (!StringUtil.isNullOrEmpty(remoteSavingRevision_))
         return;
      
      // extract the CRC32 from the filebase 
      filebase_.once("/crc32", FilebaseNative.VALUE_EVENT, 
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
            filebase_.setString("/crc32", "", new Command()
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
         filebase_.setString("/saved_revision", currentRevision_, null);
         filebase_.setString("/crc32", cleanAfterSync_, null);
         cleanAfterSync_ = null;
      }
   }

   @Override
   public void onSaveInitiated(SaveInitiatedEvent event)
   {
      if (params_ == null || event.getDocId() != params_.getId())
         return;

      // remember the current revision (we're about to commit it)
      localSavedRevision_ = currentRevision_;
      filebase_.setString("/saving_revision", localSavedRevision_, 
            null);
      
      // if we get disconnected while saving, don't leave the state hanging
      filebase_.setOnDisconnect("/saving_revision", "");
      filebase_.setOnDisconnect("/saved_revision", localSavedRevision_);
   }

   @Override
   public void onSaveFailed(SaveFailedEvent event)
   {
      // if save fails, then we need to unmark the currently saving revision
      filebase_.setString("/saving_revision", "", null);
      filebase_.cancelDisconnectOps("/saved_revision");
      filebase_.cancelDisconnectOps("/saving_revision");
      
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
                  filebase_.setString("/crc32", crc32, null);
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
                  filebase_.setString("/crc32", crc32, null);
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

      Command onConnectFailed = new Command()
      {
         @Override
         public void execute()
         {
            onComplete.execute();
            pGlobalDisplay_.get().showWarningBar(false, 
                  "Another user is currently editing the file " + 
                  FileSystemItem.getNameFromPath(params.getPath()) + ", but " +
                  "RStudio could not connect to their session. Use caution when " +
                  "saving.");
            if (hadFocus)
               editor.focus();
         }
      };

      try
      {
         // attempt to connect to the websocket (this may throw an exception if
         // we can't connect)
         filebase_ = FilebaseNative.create(url, 
               new Command()
               {
                  @Override
                  public void execute()
                  {
                     editor_ = editor;
                     params_ = params;
                     initializeFilebase(hadFocus, onComplete);
                  }
               },
               onConnectFailed);
      }
      catch (Exception e)
      {
         Debug.logException(e);
         onConnectFailed.execute();
      }
   }

   private void onSavedRevision(FilebaseSnapshot arg)
   {
      if (savedRevision_ == null) 
      {
         // we don't have the saved revision; create it and begin 
         // listening for new history entries at the saved revision
         savedRevision_ = arg.getStringValue();
         
         filebase_.getKeysSince("/history", arg.getStringValue(), 
               FilebaseNative.VALUE_EVENT, 
               new FilebaseValueCallback()
               {
                  @Override
                  public void onValue(FilebaseSnapshot val)
                  {
                     // extract the last history entry and mark it as the
                     // current revision
                     JsArrayString keys = val.getJsObjValue().keys();
                     currentRevision_ = keys.get(keys.length() - 1);
                     
                     // if more than one history entry exists past the  save
                     // point (or no save point exists, this document is dirty
                     if (keys.length() > 1 || 
                         StringUtil.isNullOrEmpty(savedRevision_))
                        dirtyState_.markDirty(false);
                     else
                        dirtyState_.markClean();
                     
                     startHistoryMonitor();
                  }
               });
      }
      else
      {
         savedRevision_ = arg.getStringValue();
         if (savedRevision_ == currentRevision_)
         {
            // if the saved revision is the current one, mark ourselves
            // fully clean
            dirtyState_.markClean();
            pServer_.get().setSourceDocumentDirty(params_.getId(), false,
                  new VoidServerRequestCallback());
         }
         else
         {
            // if the file was saved but we're already on a new revision,
            // just ignore the save
            pServer_.get().ignoreExternalEdit(params_.getId(), 
                     new VoidServerRequestCallback());
         }
      }
   }
   
   private void initializeFilebase(final boolean hadFocus,
                                   final Command onComplete)
   {
      filebase_.on("/saved_revision", FilebaseNative.VALUE_EVENT, 
            new FilebaseValueCallback()
      {
         @Override
         public void onValue(FilebaseSnapshot val)
         {
            onSavedRevision(val);
         }
      });

      filebase_.on("/saving_revision", FilebaseNative.VALUE_EVENT, 
            new FilebaseValueCallback()
      {
          @Override
          public void onValue(FilebaseSnapshot val)
          {
             remoteSavingRevision_ = val.getStringValue();
          }
      });
      
      filebase_.on("/current_write_time", FilebaseNative.VALUE_EVENT, 
            new FilebaseValueCallback()
      {
         @Override
         public void onValue(FilebaseSnapshot val)
         {
            currentWriteTime_ = val.getDoubleValue();
         }
      });
      
      filebase_.on("/previous_write_time", FilebaseNative.VALUE_EVENT, 
            new FilebaseValueCallback()
      {
         @Override
         public void onValue(FilebaseSnapshot val)
         {
            previousWriteTime_ = val.getDoubleValue();
         }
      });
      
      filebase_.onClosed(new Command() 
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
         followUser(pSharedProject_.get().getFollowingUser(), filebase_);
      }
         
      // if we're doing a one-time cursor sync, queue it
      ProjectUser syncCursorUser = pSharedProject_.get().popCursorSync(
            params_.getPath());
      if (syncCursorUser != null)
      {
         syncUserCursor(syncCursorUser, filebase_, false);
      }

      // create a new firepad (will populate the editor contents from the 
      // initialized filebase) 
      firepad_ = new Firepad(editor_, filebase_, params_.cursorColor(),
            new Command()
      {
         @Override
         public void execute()
         {
            initializeFirepad(hadFocus, onComplete);
         }
      });
   }
   
   private void initializeFirepad(boolean hadFocus, Command onComplete)
   {
      // focus the editor if it was previously focused (firepad's content
      // swapping can cause it to lose focus)
      if (hadFocus)
      {
         editor_.focus();
      }
      
      // turn off drag support during the collaborative editing session 
      // (note that we do not restore it afterwards because, even after
      // disconnection, firepad manages to leave the editor in a state in
      // which trying to drag text causes a hang; see case 5095)
      editor_.getWidget().getEditor().setDragEnabled(false);

      // write our own cursor immediately (firepad waits until the cursor
      // is focused and moved, but we want to be able to bring it into
      // view at the beginning of the session)
      JsObject cursor = JsObject.createJsObject();
      int cursorStart = editor_.getSession().getDocument().positionToIndex(
            editor_.getSelectionStart(), 0);
      int cursorEnd = editor_.getSession().getDocument().positionToIndex(
            editor_.getSelectionEnd(), 0);
      cursor.setInteger("position", cursorStart);
      cursor.setInteger("selectionEnd", cursorEnd);
      filebase_.setJSO("/users/" + 
         pSession_.get().getSessionInfo().getClientId() + "/cursor",
         cursor, null);
      
      firepad_.getFirepad().onSynced(CollabEditorPro.this);
      
      onComplete.execute();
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
   
   private void startHistoryMonitor()
   {
      // only monitor past the most recent checkpoint
      filebase_.once("/checkpoint", FilebaseNative.VALUE_EVENT, 
            new FilebaseValueCallback() 
      {
         public void onValue(FilebaseSnapshot val)
         {
            // presume we'll start at the first revision unless we have a 
            // checkpoint that says otherwise
            String startRev = "A0";
            if (val.getJsObjValue() != null &&
                !StringUtil.isNullOrEmpty(
                  val.getJsObjValue().getAsString("id")))
               startRev = val.getJsObjValue().getAsString("id");

            filebase_.onKeysSince("/history", startRev,
                  FilebaseNative.CHILD_ADDED_EVENT, 
                  new FilebaseValueCallback()
                  {
                     @Override
                     public void onValue(FilebaseSnapshot val)
                     {
                        currentRevision_ = val.getKey();
                     }
                  });
          }
      });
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
   
   private FilebaseNative filebase_;
   private Firepad firepad_ = null;
   private AceEditor editor_ = null;
   private boolean handlingExternalEdit_ = false;
   private String cleanAfterSync_ = null;
   private DirtyState dirtyState_;
   private CollabEditStartParams params_;
   private int lastRow_ = 0;

   // the revision that was last committed to disk (by any user)
   private String savedRevision_ = null;
   
   // the current revision of the document
   private String currentRevision_ = null;
   
   // a revision committed to disk by this user
   private String localSavedRevision_ = null;
   
   // a revision being committed by any user
   private String remoteSavingRevision_ = null;
   
   private double previousWriteTime_;
   private double currentWriteTime_;

   private JavaScriptObject followRegistration_;
   private ProjectUser followUser_;
}
